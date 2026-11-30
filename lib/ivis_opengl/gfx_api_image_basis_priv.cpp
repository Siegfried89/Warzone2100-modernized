/*
	This file is part of Warzone 2100.
	Copyright (C) 2022  Warzone 2100 Project

	Warzone 2100 is free software; you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation; either version 2 of the License, or
	(at your option) any later version.

	Warzone 2100 is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with Warzone 2100; if not, write to the Free Software
	Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301 USA
*/

#include "gfx_api_image_basis_priv.h"
#include "gfx_api_image_compress_priv.h"
#include "gfx_api.h"
#include "pietypes.h"

#include "lib/framework/physfs_ext.h"

#include <vector>
#include <array>
#include <atomic>
#include <cstring>
#include <mutex>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <string>
#include <algorithm>
#include <limits>

#if defined(BASIS_ENABLED)

static std::array<gfx_api::color_format_choice, gfx_api::PIXEL_FORMAT_TARGET_COUNT> bestAvailableBasisCompressionFormat_GameTextureRGBA;
static std::array<gfx_api::color_format_choice, gfx_api::PIXEL_FORMAT_TARGET_COUNT> bestAvailableBasisCompressionFormat_GameTextureRGB;
static std::array<optional<gfx_api::pixel_format>, gfx_api::PIXEL_FORMAT_TARGET_COUNT> bestAvailableBasisCompressionFormat_AlphaMask = {nullopt};
static std::array<optional<gfx_api::pixel_format>, gfx_api::PIXEL_FORMAT_TARGET_COUNT> bestAvailableBasisCompressionFormat_NormalMap = {nullopt};
static std::array<optional<gfx_api::pixel_format>, gfx_api::PIXEL_FORMAT_TARGET_COUNT> bestAvailableBasisCompressionFormat_SpecularMap = {nullopt};
static std::array<optional<gfx_api::pixel_format>, gfx_api::PIXEL_FORMAT_TARGET_COUNT> bestAvailableBasisCompressionFormat_HeightMap = {nullopt};

// MARK: - Basis Universal transcoder implementation

#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wgnu-anonymous-struct"
#pragma clang diagnostic ignored "-Wnested-anon-types"
#pragma clang diagnostic ignored "-Warray-bounds"
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-value"
#pragma GCC diagnostic ignored "-Wpedantic"
# if __GNUC__ >= 8
#  pragma GCC diagnostic ignored "-Wclass-memaccess"
# endif
#endif
#include <basisu_transcoder.h>
#if defined(__clang__)
#pragma GCC diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

static optional<basist::transcoder_texture_format> to_basis_format(gfx_api::pixel_format desiredFormat)
{
	// The transcoder produces bytes, which are the same for a format and its sRGB counterpart
	desiredFormat = gfx_api::unorm_format_for(desiredFormat);
	switch (desiredFormat)
	{
		// UNCOMPRESSED FORMATS
		case gfx_api::pixel_format::FORMAT_RGBA8_UNORM_PACK8:
			return basist::transcoder_texture_format::cTFRGBA32;
		case gfx_api::pixel_format::FORMAT_BGRA8_UNORM_PACK8:
		case gfx_api::pixel_format::FORMAT_RGB8_UNORM_PACK8:
		case gfx_api::pixel_format::FORMAT_RG8_UNORM:
		case gfx_api::pixel_format::FORMAT_R8_UNORM:
			// not supported by basis transcoder - requires separate transforms
			return nullopt;
		// COMPRESSED FORMAT
		case gfx_api::pixel_format::FORMAT_RGB_BC1_UNORM:
			return basist::transcoder_texture_format::cTFBC1_RGB;
		case gfx_api::pixel_format::FORMAT_RGBA_BC2_UNORM:
			return nullopt;
		case gfx_api::pixel_format::FORMAT_RGBA_BC3_UNORM:
			return basist::transcoder_texture_format::cTFBC3_RGBA;
		case gfx_api::pixel_format::FORMAT_R_BC4_UNORM:
			return basist::transcoder_texture_format::cTFBC4_R;
		case gfx_api::pixel_format::FORMAT_RG_BC5_UNORM:
			return basist::transcoder_texture_format::cTFBC5_RG;
		case gfx_api::pixel_format::FORMAT_RGBA_BPTC_UNORM:
			return basist::transcoder_texture_format::cTFBC7_RGBA;
		case gfx_api::pixel_format::FORMAT_RGB8_ETC1:
			return basist::transcoder_texture_format::cTFETC1_RGB;
		case gfx_api::pixel_format::FORMAT_RGB8_ETC2:
			return nullopt;
		case gfx_api::pixel_format::FORMAT_RGBA8_ETC2_EAC:
			return basist::transcoder_texture_format::cTFETC2_RGBA;
		case gfx_api::pixel_format::FORMAT_R11_EAC:
			return basist::transcoder_texture_format::cTFETC2_EAC_R11;
		case gfx_api::pixel_format::FORMAT_RG11_EAC:
			return basist::transcoder_texture_format::cTFETC2_EAC_RG11;
		case gfx_api::pixel_format::FORMAT_ASTC_4x4_UNORM:
			return basist::transcoder_texture_format::cTFASTC_4x4_RGBA;
		default:
			debug(LOG_ERROR, "Unrecognised pixel format: %zu", static_cast<size_t>(desiredFormat));
	}

	return nullopt;
}

static bool basisLibrarySupportsFormat(gfx_api::pixel_format format)
{
	// Check if it's supported by *at least* one of the basis_tex_formats
	auto bFormat = to_basis_format(format);
	if (!bFormat.has_value())
	{
		return false;
	}
	return basist::basis_is_format_supported(bFormat.value(), basist::basis_tex_format::cUASTC_LDR_4x4) || basist::basis_is_format_supported(bFormat.value(), basist::basis_tex_format::cETC1S);
}

// Finds the best format and the best one with an sRGB version in one pass (a device may support a
// compressed format but not its sRGB version)
template<size_t N>
static gfx_api::color_format_choice scanBestBasisFormats(gfx_api::pixel_format_target target, const std::array<gfx_api::pixel_format, N>& qualityOrder)
{
	gfx_api::color_format_choice choice;
	for (auto format : qualityOrder)
	{
		if (!basisLibrarySupportsFormat(format)
			|| !gfx_api::context::get().textureFormatIsSupported(target, format, gfx_api::pixel_format_usage::sampled_image))
		{
			continue;
		}
		if (!choice.plain.has_value())
		{
			choice.plain = format;
		}
		const gfx_api::pixel_format srgb = gfx_api::srgb_format_for(format);
		if (!choice.srgb.has_value() && srgb != gfx_api::pixel_format::invalid
			&& gfx_api::context::get().textureFormatIsSupported(target, srgb, gfx_api::pixel_format_usage::sampled_image))
		{
			choice.srgb = srgb;
		}
		if (choice.plain.has_value() && choice.srgb.has_value())
		{
			break;
		}
	}
	return choice;
}

static void debugBasisFormatChoice(const char* label, const gfx_api::color_format_choice& choice)
{
	debug(LOG_3D, "  * %s: %s (sRGB: %s)", label,
		(choice.plain.has_value()) ? gfx_api::format_to_str(choice.plain.value()) : "<none>",
		(choice.srgb.has_value()) ? gfx_api::format_to_str(choice.srgb.value()) : "<none>");
}

bool gfx_api::basisTranscodeSrgbComplete()
{
	for (size_t target_idx = 0; target_idx < gfx_api::PIXEL_FORMAT_TARGET_COUNT; target_idx++)
	{
		if (!bestAvailableBasisCompressionFormat_GameTextureRGBA[target_idx].srgbComplete()
			|| !bestAvailableBasisCompressionFormat_GameTextureRGB[target_idx].srgbComplete())
		{
			return false;
		}
	}
	return true;
}

void gfx_api::initBasisTranscoder()
{
	static bool basisInitialized = false;

	if (!basisInitialized)
	{
		basist::basisu_transcoder_init();
		basisInitialized = true;
	}

	for (size_t target = 0; target < gfx_api::PIXEL_FORMAT_TARGET_COUNT; target++)
	{
		bestAvailableBasisCompressionFormat_GameTextureRGBA[target] = {};
		bestAvailableBasisCompressionFormat_GameTextureRGB[target] = {};
		bestAvailableBasisCompressionFormat_AlphaMask[target] = nullopt;
		bestAvailableBasisCompressionFormat_NormalMap[target] = nullopt;
		bestAvailableBasisCompressionFormat_SpecularMap[target] = nullopt;
	}

	if (!wz_texture_compression)
	{
		// Texture compression is disabled - leave all bestAvailableBasisCompressionFormat_* variables as nullopt
		debug(LOG_3D, "Basis texture compression formats: disabled");
		return;
	}

	// gfx_api::texture_type::game_texture: a RGB / RGBA texture, possibly stored in a compressed format
	// Overall quality ranking:
	//   FORMAT_ASTC_4x4_UNORM > FORMAT_RGBA_BPTC_UNORM > FORMAT_RGBA8_ETC2_EAC (/ FORMAT_RGB8_ETC2) > FORMAT_RGBA_BC3_UNORM (DXT5) / FORMAT_RGB_BC1_UNORM (for RGB - 4bpp) > ETC1 (only RGB) > PVRTC (is generally the lowest quality)
	constexpr std::array<gfx_api::pixel_format, 4> qualityOrderRGBA = {
		gfx_api::pixel_format::FORMAT_ASTC_4x4_UNORM, // NOTE: On OpenGL, only power-of-two ASTC textures are supported.
		gfx_api::pixel_format::FORMAT_RGBA_BPTC_UNORM,
		gfx_api::pixel_format::FORMAT_RGBA8_ETC2_EAC,
		gfx_api::pixel_format::FORMAT_RGBA_BC3_UNORM };
	constexpr std::array<gfx_api::pixel_format, 2> qualityOrderRGB = { gfx_api::pixel_format::FORMAT_RGB_BC1_UNORM, gfx_api::pixel_format::FORMAT_RGB8_ETC1 };

	for (size_t target_idx = 0; target_idx < gfx_api::PIXEL_FORMAT_TARGET_COUNT; target_idx++)
	{
		gfx_api::pixel_format_target target = static_cast<gfx_api::pixel_format_target>(target_idx);
		debug(LOG_3D, "Basis target compression formats [%zu]", target_idx);
		bestAvailableBasisCompressionFormat_GameTextureRGBA[target_idx] = scanBestBasisFormats(target, qualityOrderRGBA);
		debugBasisFormatChoice("GameTextureRGBA", bestAvailableBasisCompressionFormat_GameTextureRGBA[target_idx]);
		bestAvailableBasisCompressionFormat_GameTextureRGB[target_idx] = scanBestBasisFormats(target, qualityOrderRGB);
		debugBasisFormatChoice("GameTextureRGB", bestAvailableBasisCompressionFormat_GameTextureRGB[target_idx]);

		// gfx_api::texture_type::alpha_mask:	// a single-channel texture, containing the alpha values
		// gfx_api::texture_type::specular_map: // a single-channel texture, containing the specular / luma value
		// gfx_api::texture_type::height_map:	// a single-channel texture, containing the height value
			// Is is expected that for either of the above, the single-channel value is stored in the R (and possibly GB) channels
		// Overall quality rankings: FORMAT_R11_EAC (4bpp) > FORMAT_R_BC4_UNORM (4bpp)
		constexpr std::array<gfx_api::pixel_format, 3> qualityOrderR = { gfx_api::pixel_format::FORMAT_ASTC_4x4_UNORM, gfx_api::pixel_format::FORMAT_R11_EAC, gfx_api::pixel_format::FORMAT_R_BC4_UNORM };
		for ( auto format : qualityOrderR )
		{
			if (!basisLibrarySupportsFormat(format))
			{
				continue;
			}
			if (gfx_api::context::get().textureFormatIsSupported(target, format, gfx_api::pixel_format_usage::sampled_image))
			{
				bestAvailableBasisCompressionFormat_AlphaMask[target_idx] = format;
				bestAvailableBasisCompressionFormat_SpecularMap[target_idx] = format;
				bestAvailableBasisCompressionFormat_HeightMap[target_idx] = format;
				break;
			}
		}
		debug(LOG_3D, "  * AlphaMask: %s", (bestAvailableBasisCompressionFormat_AlphaMask[target_idx].has_value()) ? gfx_api::format_to_str(bestAvailableBasisCompressionFormat_AlphaMask[target_idx].value()) : "<none>");
		debug(LOG_3D, "  * SpecularMap: %s", (bestAvailableBasisCompressionFormat_SpecularMap[target_idx].has_value()) ? gfx_api::format_to_str(bestAvailableBasisCompressionFormat_SpecularMap[target_idx].value()) : "<none>");
		debug(LOG_3D, "  * HeightMap: %s", (bestAvailableBasisCompressionFormat_HeightMap[target_idx].has_value()) ? gfx_api::format_to_str(bestAvailableBasisCompressionFormat_HeightMap[target_idx].value()) : "<none>");
	}
}

static void checkTransferFunctionMatchesTextureType(uint32_t dfd_transfer_func, gfx_api::texture_type textureType, const std::string& filename)
{
	uint32_t expected = 0;
	switch (textureType)
	{
		case gfx_api::texture_type::user_interface:
		case gfx_api::texture_type::game_texture:
			expected = basist::KTX2_KHR_DF_TRANSFER_SRGB;
			break;
		case gfx_api::texture_type::alpha_mask:
		case gfx_api::texture_type::normal_map:
		case gfx_api::texture_type::specular_map:
		case gfx_api::texture_type::height_map:
			expected = basist::KTX2_KHR_DF_TRANSFER_LINEAR;
			break;
		default:
			return;
	}

	if (dfd_transfer_func == expected)
	{
		return;
	}

	auto transferName = [](uint32_t fn) -> const char* {
		switch (fn)
		{
			case basist::KTX2_KHR_DF_TRANSFER_SRGB: return "sRGB";
			case basist::KTX2_KHR_DF_TRANSFER_LINEAR: return "linear";
			default: return "an unrecognized transfer function";
		}
	};
	if (dfd_transfer_func == basist::KTX2_KHR_DF_TRANSFER_SRGB && expected == basist::KTX2_KHR_DF_TRANSFER_LINEAR)
	{
		// A color page used as data: the format follows the texture type, so the shader gets the
		// authored bytes without the transfer function, which is needed for a mask or map.
		debug(LOG_3D, "Texture %s is tagged sRGB and loads as data, sampled without the transfer function", filename.c_str());
		return;
	}
	// A real mismatch: a linear tagged file loaded as color would be decoded as if it carried the transfer function
	debug(LOG_ERROR, "Texture %s is tagged %s but loads as a type that expects %s",
		filename.c_str(), transferName(dfd_transfer_func), transferName(expected));
}

// Determine the best available live compressed image format for the current system (+ textureType)
static optional<gfx_api::pixel_format> getBestAvailableTranscodeFormatForBasisFile(gfx_api::pixel_format_target target, const basist::ktx2_df_channel_id channel_id, gfx_api::texture_type textureType)
{
	auto target_idx = static_cast<size_t>(target);
	switch (textureType)
	{
		case gfx_api::texture_type::user_interface:
			// FUTURE TODO:
			break;
		case gfx_api::texture_type::game_texture: // a RGB / RGBA texture, generally
			if (bestAvailableBasisCompressionFormat_GameTextureRGBA[target_idx].forCurrentLighting().has_value())
			{
				// just use the best available RGBA format (if one is available)
				return bestAvailableBasisCompressionFormat_GameTextureRGBA[target_idx].forCurrentLighting();
			}
			else if (bestAvailableBasisCompressionFormat_GameTextureRGB[target_idx].forCurrentLighting().has_value())
			{
				// verify the input file is RGB
				switch (channel_id)
				{
					case basist::KTX2_DF_CHANNEL_UASTC_RGB:
						return bestAvailableBasisCompressionFormat_GameTextureRGB[target_idx].forCurrentLighting();
					default:
						break;
				}
			}
			break;
		case gfx_api::texture_type::alpha_mask:	// a single-channel texture, containing the alpha values
			return bestAvailableBasisCompressionFormat_AlphaMask[target_idx];
		case gfx_api::texture_type::normal_map:
			return bestAvailableBasisCompressionFormat_NormalMap[target_idx];
		case gfx_api::texture_type::specular_map: // a single-channel texture, containing the specular / luma value
			return bestAvailableBasisCompressionFormat_SpecularMap[target_idx];
		case gfx_api::texture_type::height_map:	// a single-channel texture, containing the height values
			return bestAvailableBasisCompressionFormat_HeightMap[target_idx];
		default:
			// unsupported
			break;
	}

	return nullopt;
}

optional<gfx_api::pixel_format> gfx_api::getBestAvailableTranscodeFormatForBasis(gfx_api::pixel_format_target target, gfx_api::texture_type textureType)
{
	switch (textureType)
	{
		case gfx_api::texture_type::user_interface:
			// FUTURE TODO:
			break;
		case gfx_api::texture_type::game_texture: // a RGB / RGBA texture, generally
			// just use the best available RGBA format (if one is available)
			return bestAvailableBasisCompressionFormat_GameTextureRGBA[static_cast<size_t>(target)].forCurrentLighting();
		case gfx_api::texture_type::alpha_mask:	// a single-channel texture, containing the alpha values
			return bestAvailableBasisCompressionFormat_AlphaMask[static_cast<size_t>(target)];
		case gfx_api::texture_type::normal_map:
			return bestAvailableBasisCompressionFormat_NormalMap[static_cast<size_t>(target)];
		case gfx_api::texture_type::specular_map: // a single-channel texture, containing the specular / luma value
			return bestAvailableBasisCompressionFormat_SpecularMap[static_cast<size_t>(target)];
		case gfx_api::texture_type::height_map:	// a single-channel texture, containing the height values
			return bestAvailableBasisCompressionFormat_HeightMap[static_cast<size_t>(target)];
		default:
			// unsupported
			break;
	}

	return nullopt;
}

static bool iVImage_Basis_Convert_Channels(gfx_api::pixel_format_target target, gfx_api::texture_type textureType, std::unique_ptr<iV_Image>& uncompressedImage)
{
	// Convert to expected # (and arrangement) of channels based on textureType
	switch (textureType)
	{
		case gfx_api::texture_type::specular_map:
		case gfx_api::texture_type::alpha_mask:
		case gfx_api::texture_type::height_map:
			// extract single channel (should always be in R)
			return uncompressedImage->convert_to_single_channel(0);
		case gfx_api::texture_type::normal_map:
			// TODO: the following must match how the build process encodes normal maps - currently, this assumes they are just encoded as RGBA (with no swizzling)
			if (uncompressedImage->channels() > 3)
			{
				if (gfx_api::context::get().textureFormatIsSupported(target, gfx_api::pixel_format::FORMAT_RGB8_UNORM_PACK8, gfx_api::pixel_format_usage::flags::sampled_image))
				{
					return uncompressedImage->convert_channels({0,1,2});
				}
			}
		default:
			break;
	}
	return false;
}

static bool checkFormatVersusMaxCompressionLevel_Basis(optional<gfx_api::max_texture_compression_level> maxLevel, gfx_api::pixel_format desiredFormat)
{
	if (maxLevel.has_value())
	{
		switch (maxLevel.value())
		{
			case gfx_api::max_texture_compression_level::same_as_source:
				return gfx_api::is_uncompressed_format(desiredFormat) || desiredFormat == gfx_api::pixel_format::FORMAT_ASTC_4x4_UNORM;
			case gfx_api::max_texture_compression_level::highest_quality:
				return desiredFormat == gfx_api::pixel_format::FORMAT_ASTC_4x4_UNORM || desiredFormat == gfx_api::pixel_format::FORMAT_RGBA_BPTC_UNORM;
		}
	}

	return true;
}

// Returns an iV_BaseImage for each mipLevel in a basis file, in the best possible format for the given texture_type (and input file) for the current system
// - game_texture: A compressed RGBA (or RGB) format, or an uncompressed format
// - alpha_mask: A compressed single-channel format, or R8 uncompressed
// - normal_map: TODO
// - specular_map: A compressed single-channel format, or R8 uncompressed
// Pass `nullopt` to desiredFormat to use the "best available" format for the current system
// MOD (Engine-Umbau Runde 3, Tempo): Zwischenspeicher fuer umgewandelte KTX2-Texturen. Das Umwandeln UASTC -> Grafikkarten-Format (BC7 usw.)
// kostete bei jedem Spielstart ein Drittel der Ladezeit (724 Seiten des Mod-Pakets). Jetzt wird jede Seite nur einmal umgewandelt und das
// Ergebnis im Benutzerordner unter cache/modtex/ abgelegt. Schluessel = Inhalt der Datei (Pruefsumme) + Zielformat + Groessengrenzen +
// Version des Umwandlers - eine geaenderte Textur, eine andere Grafikkarte oder ein neuer Umwandler ergeben einen neuen Eintrag.
// Jeder Fehler beim Lesen heisst einfach "neu umwandeln"; geschrieben wird erst unter einem Zwischennamen.
namespace
{
#if defined(BASISD_LIB_VERSION)
constexpr uint32_t MOD_TEXCACHE_TRANSCODER = BASISD_LIB_VERSION;
#else
constexpr uint32_t MOD_TEXCACHE_TRANSCODER = 0;
#endif
constexpr uint32_t MOD_TEXCACHE_VERSION = 1;
constexpr char MOD_TEXCACHE_MAGIC[8] = {'W', 'Z', 'T', 'X', 'C', 'A', 'C', 'H'};

uint64_t modTexHash(const void *data, size_t size, std::initializer_list<uint64_t> extra)
{
	uint64_t h = 1469598103934665603ull;
	auto mix = [&h](uint64_t v) { h ^= v; h *= 1099511628211ull; h ^= h >> 31; };
	const unsigned char *p = static_cast<const unsigned char *>(data);
	size_t i = 0;
	for (; i + 8 <= size; i += 8) { uint64_t w; memcpy(&w, p + i, 8); mix(w); }
	uint64_t tail = 0;
	for (size_t k = 0; i < size; ++i, ++k) { tail |= static_cast<uint64_t>(p[i]) << (8 * k); }
	mix(tail);
	mix(static_cast<uint64_t>(size));
	for (uint64_t e : extra) { mix(e); }
	return h;
}

std::filesystem::path modTexCacheDir()
{
	const char *wd = PHYSFS_getWriteDir();
	if (wd == nullptr || *wd == '\0') { return {}; }
	const std::string s = std::string(wd) + "/cache/modtex";
	return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t *>(s.data()), s.size()));
}

std::filesystem::path modTexCachePath(uint64_t key)
{
	const std::filesystem::path dir = modTexCacheDir();
	if (dir.empty()) { return {}; }
	char name[32];
	snprintf(name, sizeof(name), "%016llx.bin", static_cast<unsigned long long>(key));
	return dir / name;
}

struct ModTexLevelHdr
{
	uint32_t rowLength, imageHeight, width, height;
	uint64_t size;
};

/// einmal je Programmlauf: ist der Speicher groesser als 1,5 GB, die am laengsten nicht benutzten Eintraege loeschen (bis unter 1 GB) -
/// alte Eintraege entstehen, wenn sich Texturen des Mod-Pakets aendern
void modTexCacheTrimOnce()
{
	static std::once_flag s_once;
	std::call_once(s_once, [] {
		const std::filesystem::path dir = modTexCacheDir();
		std::error_code ec;
		if (dir.empty() || !std::filesystem::is_directory(dir, ec)) { return; }
		struct E { std::filesystem::path p; std::filesystem::file_time_type t; uintmax_t size; };
		std::vector<E> all;
		uintmax_t total = 0;
		for (const auto &de : std::filesystem::directory_iterator(dir, ec))
		{
			std::error_code e2;
			if (!de.is_regular_file(e2)) { continue; }
			const uintmax_t sz = de.file_size(e2);
			if (e2) { continue; }
			const std::string name = de.path().filename().string();
			if (name.find(".tmp") != std::string::npos) { std::filesystem::remove(de.path(), e2); continue; }   // Reste abgebrochener Schreibvorgaenge
			all.push_back({de.path(), de.last_write_time(e2), sz});
			total += sz;
		}
		constexpr uintmax_t LIMIT = 1536ull << 20, TARGET = 1024ull << 20;
		if (total <= LIMIT) { return; }
		std::sort(all.begin(), all.end(), [](const E &a, const E &b) { return a.t < b.t; });
		for (const E &e : all)
		{
			if (total <= TARGET) { break; }
			std::error_code e2;
			if (std::filesystem::remove(e.p, e2)) { total -= e.size; }
		}
	});
}

bool modTexCacheRead(uint64_t key, gfx_api::pixel_format format, std::vector<std::unique_ptr<iV_BaseImage>> &out)
{
	modTexCacheTrimOnce();
	const std::filesystem::path path = modTexCachePath(key);
	if (path.empty()) { return false; }
	std::ifstream in(path, std::ios::binary);
	if (!in) { return false; }
	char magic[8];
	uint64_t k = 0;
	uint32_t ver = 0, trans = 0, fmt = 0, levels = 0;
	in.read(magic, 8);
	in.read(reinterpret_cast<char *>(&ver), 4); in.read(reinterpret_cast<char *>(&trans), 4);
	in.read(reinterpret_cast<char *>(&k), 8); in.read(reinterpret_cast<char *>(&fmt), 4); in.read(reinterpret_cast<char *>(&levels), 4);
	if (!in || memcmp(magic, MOD_TEXCACHE_MAGIC, 8) != 0 || ver != MOD_TEXCACHE_VERSION || trans != MOD_TEXCACHE_TRANSCODER || k != key
		|| fmt != static_cast<uint32_t>(format) || levels == 0 || levels > 20)
	{
		return false;
	}
	std::vector<std::unique_ptr<iV_BaseImage>> images;
	for (uint32_t l = 0; l < levels; ++l)
	{
		ModTexLevelHdr h{};
		in.read(reinterpret_cast<char *>(&h), sizeof(h));
		if (!in || h.size == 0 || h.size > (256u << 20) || h.width == 0 || h.height == 0) { return false; }
		auto img = std::make_unique<iV_CompressedImage>();
		if (!img->allocate(format, static_cast<size_t>(h.size), h.rowLength, h.imageHeight, h.width, h.height, false)) { return false; }
		in.read(reinterpret_cast<char *>(img->uint64_w()), static_cast<std::streamsize>(h.size));
		if (!in) { return false; }
		images.push_back(std::move(img));
	}
	out = std::move(images);
	in.close();
	std::error_code ec;
	std::filesystem::last_write_time(path, std::filesystem::file_time_type::clock::now(), ec);   // zuletzt benutzt (fuer das Aufraeumen)
	return true;
}

void modTexCacheWrite(uint64_t key, gfx_api::pixel_format format, const std::vector<std::unique_ptr<iV_BaseImage>> &images)
{
	const std::filesystem::path path = modTexCachePath(key);
	if (path.empty() || images.empty()) { return; }
	std::error_code ec;
	std::filesystem::create_directories(path.parent_path(), ec);
	static std::atomic<uint64_t> s_tmpCounter{0};
	std::filesystem::path tmp = path;
	tmp += ".tmp" + std::to_string(s_tmpCounter.fetch_add(1));
	{
		std::ofstream o(tmp, std::ios::binary | std::ios::trunc);
		if (!o) { return; }
		const uint32_t ver = MOD_TEXCACHE_VERSION, trans = MOD_TEXCACHE_TRANSCODER, fmt = static_cast<uint32_t>(format);
		const uint32_t levels = static_cast<uint32_t>(images.size());
		o.write(MOD_TEXCACHE_MAGIC, 8);
		o.write(reinterpret_cast<const char *>(&ver), 4); o.write(reinterpret_cast<const char *>(&trans), 4);
		o.write(reinterpret_cast<const char *>(&key), 8); o.write(reinterpret_cast<const char *>(&fmt), 4); o.write(reinterpret_cast<const char *>(&levels), 4);
		for (const auto &img : images)
		{
			const ModTexLevelHdr h{img->bufferRowLength(), img->bufferImageHeight(), img->width(), img->height(), static_cast<uint64_t>(img->data_size())};
			o.write(reinterpret_cast<const char *>(&h), sizeof(h));
			o.write(reinterpret_cast<const char *>(img->data()), static_cast<std::streamsize>(img->data_size()));
		}
		if (!o) { o.close(); std::filesystem::remove(tmp, ec); return; }
	}
	std::filesystem::rename(tmp, path, ec);
	if (ec) { std::filesystem::remove(tmp, ec); }
}
}

static std::vector<std::unique_ptr<iV_BaseImage>> loadiVImagesFromFile_Basis_Data(const void* pData, uint32_t dataSize, const std::string& filename, gfx_api::texture_type textureType, gfx_api::pixel_format_target target, optional<gfx_api::pixel_format> desiredFormat /*= nullopt*/, uint32_t maxWidth /*= UINT32_MAX*/, uint32_t maxHeight /*= UINT32_MAX*/, optional<size_t> maxMips = nullopt)
{
	basist::ktx2_transcoder transcoder;
	if (!transcoder.init(pData, dataSize))
	{
		debug(LOG_ERROR, "Failed to initialize ktx2_transcoder for file: %s", filename.c_str());
		return {};
	}

	if (!transcoder.is_uastc())
	{
		debug(LOG_ERROR, "Unsupported: ktx2 file does not use UASTC supercompression format: %s", filename.c_str());
		return {};
	}

	checkTransferFunctionMatchesTextureType(transcoder.get_dfd_transfer_func(), textureType, filename);

	auto format = basist::transcoder_texture_format::cTFRGBA32; // standard full uncompressed format
	auto internalFormat = gfx_api::pixel_format::FORMAT_RGBA8_UNORM_PACK8;
	if (!desiredFormat.has_value())
	{
		desiredFormat = getBestAvailableTranscodeFormatForBasisFile(target, transcoder.get_dfd_channel_id0(), textureType);
	}
	if (desiredFormat.has_value() && !gfx_api::is_uncompressed_format(desiredFormat.value()))
	{
		if (checkFormatVersusMaxCompressionLevel_Basis(gfx_api::getMaxTextureCompressionLevelOverride(filename), desiredFormat.value()))
		{
			auto basisFormat = to_basis_format(desiredFormat.value());
			if (basisFormat.has_value())
			{
				format = basisFormat.value();
				internalFormat = desiredFormat.value();
			}
			else
			{
				ASSERT(basisFormat.has_value(), "Failed to convert target internal format (%u) to basis format", (unsigned)desiredFormat.value());
			}
		}
		else
		{
			debug(LOG_WZ, "Texture compression override prevented transcoding to %s for file: %s", format_to_str(desiredFormat.value()), filename.c_str());
		}
	}

	if (!basist::basis_is_format_supported(format, transcoder.get_basis_tex_format()))
	{
		const char* formatName = basist::basis_get_format_name(format);
		debug(LOG_ERROR, "Basis transcoder was not compiled with support for format: %s; failed to transcode file: %s", (formatName) ? formatName : "", filename.c_str());
		return {};
	}

	std::vector<std::unique_ptr<iV_BaseImage>> outputImages;
	// MOD (Runde 3): fertig umgewandelt im Zwischenspeicher?
	const bool modCacheable = !basist::basis_transcoder_format_is_uncompressed(format);
	uint64_t modCacheKey = 0;
	if (modCacheable)
	{
		modCacheKey = modTexHash(pData, dataSize, {static_cast<uint64_t>(internalFormat), static_cast<uint64_t>(format), static_cast<uint64_t>(textureType),
			static_cast<uint64_t>(target), maxWidth, maxHeight, maxMips.has_value() ? static_cast<uint64_t>(maxMips.value()) : ~0ull});
		if (modTexCacheRead(modCacheKey, internalFormat, outputImages)) { return outputImages; }
		outputImages.clear();
	}

	uint32_t mipmapLevels = transcoder.get_levels();
	uint32_t width = transcoder.get_width();
	uint32_t height = transcoder.get_height();
	debug(LOG_WZ, "%s: Width x Height: (%u x %u); Mipmap levels: %u", filename.c_str(), width, height, mipmapLevels);

	// for now, these are both zero - if we need support for layers or faces in the future, we'll need some nested loops
	uint32_t layerIndex = 0;
	uint32_t faceIndex = 0;

	for (uint32_t levelIndex = 0; levelIndex < transcoder.get_levels(); levelIndex++)
	{
		basist::ktx2_image_level_info level_info;
		if (!transcoder.get_image_level_info(level_info, levelIndex, layerIndex, faceIndex))
		{
			debug(LOG_ERROR, "Failed retrieving image level info (%u %u %u) for: %s", levelIndex, layerIndex, faceIndex, filename.c_str());
			return {};
		}

		if (level_info.m_orig_width > maxWidth || level_info.m_orig_height > maxHeight)
		{
			debug(LOG_WZ, "Skipping level [%u] (%u x %u) - exceeds maxWidth or maxHeight: %d x %d", levelIndex, level_info.m_orig_width, level_info.m_orig_height, maxWidth, maxHeight);
			continue;
		}

		std::unique_ptr<iV_Image> uncompressedOutput;
		std::unique_ptr<iV_CompressedImage> compressedOutput;
		uint32_t bytes_per_block_or_pixel = basist::basis_get_bytes_per_block_or_pixel(format);
		uint32_t numBlocksOrPixels = 0;
		if (basist::basis_transcoder_format_is_uncompressed(format))
		{
			ASSERT_OR_RETURN({}, format == basist::transcoder_texture_format::cTFRGBA32, "Unsupported uncompressed format: %u", (unsigned)format);
			numBlocksOrPixels = level_info.m_orig_width * level_info.m_orig_height;

			uncompressedOutput = std::make_unique<iV_Image>();
			if (!uncompressedOutput->allocate(level_info.m_orig_width, level_info.m_orig_height, 4, false)) // hard-coded for RGBA32 for now
			{
				debug(LOG_ERROR, "Failed to allocate memory for uncompressed image buffer");
				return {};
			}
		}
		else
		{
			numBlocksOrPixels = level_info.m_total_blocks;
			uint32_t outputSize = numBlocksOrPixels * bytes_per_block_or_pixel;

			compressedOutput = std::make_unique<iV_CompressedImage>();
			if (!compressedOutput->allocate(internalFormat, outputSize, level_info.m_width, level_info.m_height, level_info.m_orig_width, level_info.m_orig_height, false))
			{
				debug(LOG_ERROR, "Failed to allocate memory for buffer");
				return {};
			}
		}

		uint32_t decode_flags = 0;
		void* pOutput_blocks = nullptr;
		if (uncompressedOutput)
		{
			pOutput_blocks = uncompressedOutput->bmp_w();
		}
		else
		{
			pOutput_blocks = compressedOutput->uint64_w();
		}
		if (!transcoder.transcode_image_level(levelIndex, layerIndex, faceIndex, pOutput_blocks, numBlocksOrPixels, format, decode_flags))
		{
			debug(LOG_ERROR, "Failed transcoding image level (%u %u %u) for: %s", levelIndex, layerIndex, faceIndex, filename.c_str());
			return {};
		}

		if (basist::basis_transcoder_format_is_uncompressed(format))
		{
			// Convert to expected # (and arrangement) of channels based on textureType
			iVImage_Basis_Convert_Channels(target, textureType, uncompressedOutput);
			if (desiredFormat.has_value())
			{
				// The transcoder outputs UNORM bytes, which are also valid for the sRGB format
				ASSERT(gfx_api::format_bytes_compatible(uncompressedOutput->pixel_format(), desiredFormat.value()), "Input desiredFormat (%d) does not match converted output format (%d)", static_cast<int>(desiredFormat.value()), static_cast<int>(uncompressedOutput->pixel_format()));
			}

			outputImages.push_back(std::move(uncompressedOutput));
		}
		else
		{
			outputImages.push_back(std::move(compressedOutput));
		}

		if (maxMips.has_value() && outputImages.size() >= maxMips.value())
		{
			break;
		}
	}

	transcoder.clear();

	if (modCacheable && !outputImages.empty()) { modTexCacheWrite(modCacheKey, internalFormat, outputImages); }   // MOD (Runde 3)
	return outputImages;
}

// Returns an iV_BaseImage for each mipLevel in a basis file, in the desiredFormat (if supported by the basis transcoder)
static std::vector<std::unique_ptr<iV_BaseImage>> loadiVImagesFromFile_Basis_internal(const std::string& filename, gfx_api::texture_type textureType, gfx_api::pixel_format_target target,  optional<gfx_api::pixel_format> desiredFormat /*= nullopt*/, uint32_t maxWidth /*= UINT32_MAX*/, uint32_t maxHeight /*= UINT32_MAX*/, optional<size_t> maxMips)
{
	PHYSFS_file	*fp = PHYSFS_openRead(filename.c_str());
	debug(LOG_3D, "Reading...[directory: %s] %s", PHYSFS_getRealDir(filename.c_str()), filename.c_str());
	ASSERT_OR_RETURN({}, fp != nullptr, "Could not open %s", filename.c_str());
	PHYSFS_sint64 filesize = PHYSFS_fileLength(fp);
	ASSERT_OR_RETURN({}, filesize < static_cast<PHYSFS_sint64>(std::numeric_limits<uint32_t>::max()), "\"%s\" filesize >= std::numeric_limits<uint32_t>::max()", filename.c_str());
	std::vector<unsigned char> buffer;
	buffer.resize(filesize);
	PHYSFS_sint64 readSize = WZ_PHYSFS_readBytes(fp, buffer.data(), filesize);
	if (readSize < filesize)
	{
		debug(LOG_FATAL, "WZ_PHYSFS_readBytes(%s) failed with error: %s\n", filename.c_str(), WZ_PHYSFS_getLastError());
		PHYSFS_close(fp);
		return {};
	}
	PHYSFS_close(fp);
	return loadiVImagesFromFile_Basis_Data(buffer.data(), static_cast<uint32_t>(filesize), filename, textureType, target, desiredFormat, maxWidth, maxHeight, maxMips);
}

// Returns an iV_BaseImage for each mipLevel in a basis file, in the desiredFormat (if supported by the basis transcoder)
std::vector<std::unique_ptr<iV_BaseImage>> gfx_api::loadiVImagesFromFile_Basis(const std::string& filename, gfx_api::texture_type textureType, gfx_api::pixel_format_target target, optional<gfx_api::pixel_format> desiredFormat /*= nullopt*/, uint32_t maxWidth /*= UINT32_MAX*/, uint32_t maxHeight /*= UINT32_MAX*/)
{
	return loadiVImagesFromFile_Basis_internal(filename, textureType, target, desiredFormat, maxWidth, maxHeight, nullopt);
}

gfx_api::texture* gfx_api::loadImageTextureFromFile_KTX2(const std::string& filename, gfx_api::texture_type textureType, int maxWidth /*= -1*/, int maxHeight /*= -1*/)
{
	uint32_t maxWidth_u32 = (maxWidth > 0) ? static_cast<uint32_t>(maxWidth) : UINT32_MAX;
	uint32_t maxHeight_u32 = (maxHeight > 0) ? static_cast<uint32_t>(maxHeight) : UINT32_MAX;

	std::vector<std::unique_ptr<iV_BaseImage>> images;
	// MOD (29.11.): im Voraus von den Hilfsfaeden umgewandelt (nur ohne Groessengrenze - der Vorlauf wandelt alle Stufen um)
	if (!(maxWidth > 0 || maxHeight > 0) && gfx_api::modKtx2Take(filename, textureType, images) && !images.empty()) { }
	else { images = gfx_api::loadiVImagesFromFile_Basis(filename.c_str(), textureType, gfx_api::pixel_format_target::texture_2d, nullopt /* auto-detect best possible format */, maxWidth_u32, maxHeight_u32); }
	if (images.empty())
	{
		// Failed to load
		return nullptr;
	}

	// Create a new compatible gpu texture object
	size_t mipmap_levels = images.size();
	unsigned int toplevel_width = images[0]->width();
	unsigned int toplevel_height = images[0]->height();
	auto uploadFormat = images[0]->pixel_format();
	if (textureType == gfx_api::texture_type::game_texture)
	{
		// The transcode falls back to an uncompressed format, which comes back as UNORM
		uploadFormat = gfx_api::colorTextureFormat(gfx_api::pixel_format_target::texture_2d, uploadFormat);
		gfx_api::noteColorTextureFormat(uploadFormat, filename);
	}
	std::unique_ptr<gfx_api::texture> pTexture = std::unique_ptr<gfx_api::texture>(gfx_api::context::get().create_texture(mipmap_levels, toplevel_width, toplevel_height, uploadFormat, filename));

	// Upload image levels to texture
	for (size_t i = 0; i < mipmap_levels; i++)
	{
		unsigned int expected_width = std::max<unsigned int>(1, toplevel_width >> i);
		unsigned int expected_height = std::max<unsigned int>(1, toplevel_height >> i);

		ASSERT_OR_RETURN(nullptr, images[i]->width() == expected_width && images[i]->height() == expected_height, "Actual mip-level dimensions (%u x %u) do not match expected dimensions (%u x %u) for level[%zu] in image: %s", images[i]->width(), images[i]->height(), expected_width, expected_height, i, filename.c_str());

		bool uploadResult = pTexture->upload(i, *(images[i]));
		ASSERT_OR_RETURN(nullptr, uploadResult, "Failed to upload buffer to image");
	}

	return pTexture.release();
}

std::unique_ptr<iV_Image> gfx_api::loadUncompressedImageFromFile_KTX2(const std::string& filename, gfx_api::texture_type textureType, gfx_api::pixel_format_target target, int maxWidth /*= -1*/, int maxHeight /*= -1*/)
{
	uint32_t maxWidth_u32 = (maxWidth > 0) ? static_cast<uint32_t>(maxWidth) : UINT32_MAX;
	uint32_t maxHeight_u32 = (maxHeight > 0) ? static_cast<uint32_t>(maxHeight) : UINT32_MAX;

	auto images = loadiVImagesFromFile_Basis_internal(filename.c_str(), textureType, target, WZ_BASIS_UNCOMPRESSED_FORMAT, maxWidth_u32, maxHeight_u32, 1);
	if (images.empty())
	{
		// Failed to load
		return nullptr;
	}
	ASSERT(images.size() == 1, "Should only be a single - top-level - mip level");

	// Verify it's an iV_Image (uncompressed) - which it should be!
	iV_Image* pUncompressedImage = dynamic_cast<iV_Image*>(images[0].get());
	ASSERT(pUncompressedImage != nullptr, "Returned image is not uncompressed??");
	if (pUncompressedImage)
	{
		images[0].release();
	}
	return std::unique_ptr<iV_Image>(pUncompressedImage);
}

#endif
