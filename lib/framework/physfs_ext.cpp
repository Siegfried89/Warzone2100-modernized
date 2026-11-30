/*
	This file is part of Warzone 2100.
	Copyright (C) 2005-2020  Warzone 2100 Project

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

#include "physfs_ext.h"
#include "string_ext.h"
#include "frame.h"

#include <set>
#include <nonstd/optional.hpp>
using nonstd::optional;
using nonstd::nullopt;

bool WZ_PHYSFS_enumerateFiles(const char *dir, const std::function<bool (const char* file)>& enumFunc)
{
	char **files = PHYSFS_enumerateFiles(dir);
	if (!files)
	{
		debug(LOG_ERROR, "PHYSFS_enumerateFiles(\"%s\") failed: %s", dir, WZ_PHYSFS_getLastError());
		return false;
	}
	for (char **i = files; *i != nullptr; ++i)
	{
		if (!enumFunc(*i))
		{
			break;
		}
	}
	PHYSFS_freeList(files);
	return true;
}

enum class ExtendedEnumResult
{
	Failure,
	EnumFuncStoppedEnumeration,
	Complete
};
static ExtendedEnumResult WZ_PHYSFS_enumerateFilesEx_Impl(const std::string& baseDir, std::string dir, const std::function<bool (const char* file)>& enumFunc, bool recurse)
{
	ExtendedEnumResult result = ExtendedEnumResult::Complete;
	std::string fullEnumPath = baseDir;
	if (!dir.empty())
	{
		fullEnumPath += "/" + dir;
	}
	char **files = PHYSFS_enumerateFiles(fullEnumPath.c_str());
	if (!files)
	{
		debug(LOG_ERROR, "PHYSFS_enumerateFiles(\"%s\") failed: %s", fullEnumPath.c_str(), WZ_PHYSFS_getLastError());
		return ExtendedEnumResult::Failure;
	}
	if (!strEndsWith(fullEnumPath, "/"))
	{
		fullEnumPath += "/";
	}
	if (!dir.empty() && !strEndsWith(dir, "/"))
	{
		dir += "/";
	}
	std::string fullPath;
	std::string relativePath;
	for (char **i = files; *i != nullptr; ++i)
	{
		fullPath = fullEnumPath;
		fullPath.append(*i);
		if (WZ_PHYSFS_isDirectory(fullPath.c_str()))
		{
			if (recurse)
			{
				std::string relativeRecurseDir = dir + *i;
				if (WZ_PHYSFS_enumerateFilesEx_Impl(baseDir, relativeRecurseDir, enumFunc, recurse) == ExtendedEnumResult::EnumFuncStoppedEnumeration)
				{
					result = ExtendedEnumResult::EnumFuncStoppedEnumeration;
					break;
				}
			}
			continue;
		}
		relativePath = dir;
		relativePath.append(*i);
		if (!enumFunc(relativePath.c_str()))
		{
			result = ExtendedEnumResult::EnumFuncStoppedEnumeration;
			break;
		}
	}
	PHYSFS_freeList(files);
	return result;
}

bool WZ_PHYSFS_enumerateFilesEx(const std::string &dir, const std::function<bool (const char* file)>& enumFunc, bool recurse /*= false*/)
{
	return WZ_PHYSFS_enumerateFilesEx_Impl(dir, "", enumFunc, recurse) == ExtendedEnumResult::Complete;
}

bool WZ_PHYSFS_enumerateFolders(const std::string &dir, const std::function<bool (const char* folder)>& enumFunc)
{
	char **files = PHYSFS_enumerateFiles(dir.c_str());
	if (!files)
	{
		debug(LOG_ERROR, "PHYSFS_enumerateFiles(\"%s\") failed: %s", dir.c_str(), WZ_PHYSFS_getLastError());
		return false;
	}
	std::string baseDir = dir;
	if (!strEndsWith(baseDir, "/"))
	{
		baseDir += "/";
	}
	std::string isDir;
	for (char **i = files; *i != nullptr; ++i)
	{
		isDir = baseDir;
		isDir.append(*i);
		if (!WZ_PHYSFS_isDirectory(isDir.c_str()))
		{
			continue;
		}
		if (!enumFunc(*i))
		{
			break;
		}
	}
	PHYSFS_freeList(files);
	return true;
}

bool WZ_PHYSFS_createPlatformPrefDir(const WzString& basePath, const WzString& appendPath)
{
	// Get the existing writeDir if any (to properly reset it after)
	optional<std::string> originalWriteDir;
	const char* pTmp = PHYSFS_getWriteDir();
	if (pTmp)
	{
		originalWriteDir = std::string(pTmp);
	}
	pTmp = nullptr;

	// Create the folders within the basePath if they don't exist

	if (!PHYSFS_setWriteDir(basePath.toUtf8().c_str())) // Workaround for PhysFS not creating the writedir as expected.
	{
		debug(LOG_FATAL, "Error setting write directory to \"%s\": %s",
			  basePath.toUtf8().c_str(), WZ_PHYSFS_getLastError());
		return false;
	}

	WzString currentBasePath = basePath;
	const std::vector<WzString> appendPaths = appendPath.split(PHYSFS_getDirSeparator());
	for (const auto &folder : appendPaths)
	{
		if (!PHYSFS_mkdir(folder.toUtf8().c_str()))
		{
			debug(LOG_FATAL, "Error creating directory \"%s\" in \"%s\": %s",
				  folder.toUtf8().c_str(), PHYSFS_getWriteDir(), WZ_PHYSFS_getLastError());
			return false;
		}

		currentBasePath += PHYSFS_getDirSeparator();
		currentBasePath += folder;

		if (!PHYSFS_setWriteDir(currentBasePath.toUtf8().c_str())) // Workaround for PhysFS not creating the writedir as expected.
		{
			debug(LOG_FATAL, "Error setting write directory to \"%s\": %s",
				  currentBasePath.toUtf8().c_str(), WZ_PHYSFS_getLastError());
			return false;
		}
	}

	// Reset to original write dir
	PHYSFS_setWriteDir((originalWriteDir.has_value()) ? originalWriteDir.value().c_str() : nullptr);

	return true;
}

bool filenameEndWithExtension(const char *filename, const char *extension)
{
	if (nullptr == filename)
	{
		return false;
	}

	size_t filenameLength = strlen(filename);
	size_t extensionLength = strlen(extension);
	return extensionLength < filenameLength && 0 == strcmp(filename + filenameLength - extensionLength, extension);
}

typedef std::pair<const char*, time_t> SaveTimePair;
struct compareTimes {
	bool operator()(const SaveTimePair &lhs,
					const SaveTimePair &rhs) const {
		return lhs.second < rhs.second;
	}
};

int WZ_PHYSFS_cleanupOldFilesInFolder(const char *path, const char *extension, int fileLimit, const std::function<bool (const char *fileName)>& deleteFileFunction)
{
	ASSERT_OR_RETURN(-1, extension != nullptr, "Null extension");
	CleanupFileEnumFilterFunctions filterFuncs;
	filterFuncs.fileNameFilterFunction = [extension](const char *fileName) -> bool {
		return filenameEndWithExtension(fileName, extension);
	};
	return WZ_PHYSFS_cleanupOldFilesInFolder(path, filterFuncs, fileLimit, deleteFileFunction);
}

int WZ_PHYSFS_cleanupOldFilesInFolder(const char *path, const CleanupFileEnumFilterFunctions& fileFilterFunctions, int fileLimit, const std::function<bool (const char *fileName)>& deleteFileFunction)
{
	ASSERT_OR_RETURN(-1, path != nullptr, "Null path");
	ASSERT_OR_RETURN(-1, deleteFileFunction != nullptr, "No deleteFileFunction");
	char **i, **files;
	files = PHYSFS_enumerateFiles(path);
	ASSERT_OR_RETURN(-1, files, "PHYSFS_enumerateFiles(\"%s\") failed: %s", path, WZ_PHYSFS_getLastError());
	int nfiles = 0;
	for (i = files; *i != nullptr; ++i)
	{
		if (fileFilterFunctions.fileNameFilterFunction != nullptr && !fileFilterFunctions.fileNameFilterFunction(*i))
		{
			continue;
		}
		nfiles++;
	}
	if (nfiles <= fileLimit || nfiles <= 0)
	{
		PHYSFS_freeList(files);
		return 0;
	}

	// too many files
	debug(LOG_SAVE, "found %i matching files in %s, limit is %i", nfiles, path, fileLimit);

	// build a sorted list of file + save time
	std::multiset<SaveTimePair, compareTimes> fileTimes;
	char savefile[PATH_MAX];
	for (i = files; *i != nullptr; ++i)
	{
		if (fileFilterFunctions.fileNameFilterFunction != nullptr && !fileFilterFunctions.fileNameFilterFunction(*i))
		{
			continue;
		}
		/* Gather save-time */
		snprintf(savefile, sizeof(savefile), "%s/%s", path, *i);
		time_t savetime = WZ_PHYSFS_getLastModTime(savefile);
		if (fileFilterFunctions.fileLastModifiedFilterFunction != nullptr && !fileFilterFunctions.fileLastModifiedFilterFunction(savetime))
		{
			continue;
		}
		fileTimes.insert(SaveTimePair{*i, savetime});
	}

	// now delete the oldest
	int numFilesDeleted = 0;
	while (nfiles > fileLimit && !fileTimes.empty())
	{
		const char* pOldestFilename = fileTimes.begin()->first;
		char oldestSavePath[PATH_MAX];
		snprintf(oldestSavePath, sizeof(oldestSavePath), "%s/%s", path, pOldestFilename);
		if (deleteFileFunction(oldestSavePath))
		{
			++numFilesDeleted;
			--nfiles;
		}
		fileTimes.erase(fileTimes.begin());
		if (fileLimit < 0)
		{
			break;
		}
	}
	fileTimes.clear();
	PHYSFS_freeList(files);
	return numFilesDeleted;
}

// MARK: - Buffered archive reading (30.11.)

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>
#include <sys/types.h>
#include <sys/stat.h>

namespace
{
constexpr size_t WZ_BUFIO_SIZE = 32 * 1024;
constexpr PHYSFS_uint64 WZ_BUFIO_NOWHERE = ~static_cast<PHYSFS_uint64>(0);

#if defined(WZ_OS_WIN)
typedef HANDLE WzRawFile;   // Win32 handle: no C runtime stream (its table is limited to 512 open streams)
static const WzRawFile WZ_NO_FILE = INVALID_HANDLE_VALUE;
#else
typedef FILE *WzRawFile;
static const WzRawFile WZ_NO_FILE = nullptr;
#endif

struct WzBufferedIo
{
	std::string path;
	WzRawFile fp = WZ_NO_FILE;
	PHYSFS_uint64 length = 0;
	PHYSFS_uint64 pos = 0;                      // logical read position
	PHYSFS_uint64 fpPos = WZ_BUFIO_NOWHERE;     // where fp stands (saves a seek per refill)
	PHYSFS_uint64 bufStart = 0;                 // file offset of buf[0]
	size_t bufLen = 0;                          // valid bytes in buf
	std::vector<uint8_t> buf;
};

#if defined(WZ_OS_WIN)
std::vector<wchar_t> wzWidePath(const std::string &path)
{
	const int wlen = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
	if (wlen <= 0) { return {}; }
	std::vector<wchar_t> wpath(static_cast<size_t>(wlen), 0);
	if (MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, wpath.data(), wlen) == 0) { return {}; }
	return wpath;
}
#endif

WzRawFile wzOpenReadBinary(const std::string &path)
{
#if defined(WZ_OS_WIN)
	const std::vector<wchar_t> wpath = wzWidePath(path);
	if (wpath.empty()) { return WZ_NO_FILE; }
	return CreateFileW(wpath.data(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
#else
	return fopen(path.c_str(), "rb");
#endif
}

void wzCloseFile(WzRawFile f)
{
#if defined(WZ_OS_WIN)
	CloseHandle(f);
#else
	fclose(f);
#endif
}

/// length of the file, -1 on error
PHYSFS_sint64 wzFileLength(WzRawFile f)
{
#if defined(WZ_OS_WIN)
	LARGE_INTEGER size;
	return GetFileSizeEx(f, &size) ? static_cast<PHYSFS_sint64>(size.QuadPart) : -1;
#else
	if (fseeko(f, 0, SEEK_END) != 0) { return -1; }
	return static_cast<PHYSFS_sint64>(ftello(f));
#endif
}

bool wzIsRegularFile(const std::string &path)
{
#if defined(WZ_OS_WIN)
	const std::vector<wchar_t> wpath = wzWidePath(path);
	if (wpath.empty()) { return false; }
	const DWORD attr = GetFileAttributesW(wpath.data());
	return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) == 0;
#else
	struct stat st;
	return stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode);
#endif
}

bool wzSeekFile(WzBufferedIo *b, PHYSFS_uint64 offset)
{
	if (b->fpPos == offset) { return true; }
#if defined(WZ_OS_WIN)
	LARGE_INTEGER to;
	to.QuadPart = static_cast<LONGLONG>(offset);
	const bool ok = SetFilePointerEx(b->fp, to, nullptr, FILE_BEGIN) != 0;
#else
	const bool ok = fseeko(b->fp, static_cast<off_t>(offset), SEEK_SET) == 0;
#endif
	b->fpPos = ok ? offset : WZ_BUFIO_NOWHERE;
	return ok;
}

size_t wzReadFile(WzBufferedIo *b, void *dst, size_t n)
{
#if defined(WZ_OS_WIN)
	size_t got = 0;
	while (got < n)
	{
		DWORD chunk = 0;
		const DWORD want = static_cast<DWORD>(std::min<size_t>(n - got, 0x40000000));
		if (!ReadFile(b->fp, static_cast<uint8_t *>(dst) + got, want, &chunk, nullptr) || chunk == 0) { break; }
		got += chunk;
	}
	if (got < n) { b->fpPos = WZ_BUFIO_NOWHERE; } else { b->fpPos += got; }
	return got;
#else
	const size_t got = fread(dst, 1, n, b->fp);
	if (got < n)
	{
		clearerr(b->fp);
		b->fpPos = WZ_BUFIO_NOWHERE;
	}
	else
	{
		b->fpPos += got;
	}
	return got;
#endif
}

PHYSFS_Io *wzCreateBufferedIo(const std::string &path);

PHYSFS_sint64 wzBufRead(PHYSFS_Io *io, void *buffer, PHYSFS_uint64 len)
{
	WzBufferedIo *b = static_cast<WzBufferedIo *>(io->opaque);
	if (b->pos >= b->length || len == 0) { return 0; }
	len = std::min(len, b->length - b->pos);
	uint8_t *out = static_cast<uint8_t *>(buffer);
	PHYSFS_uint64 done = 0;
	while (done < len)
	{
		if (b->pos >= b->bufStart && b->pos < b->bufStart + b->bufLen)
		{
			const size_t off = static_cast<size_t>(b->pos - b->bufStart);
			const size_t n = static_cast<size_t>(std::min<PHYSFS_uint64>(b->bufLen - off, len - done));
			memcpy(out + done, b->buf.data() + off, n);
			done += n;
			b->pos += n;
			continue;
		}
		const PHYSFS_uint64 rest = len - done;
		if (!wzSeekFile(b, b->pos)) { break; }
		if (rest >= WZ_BUFIO_SIZE)
		{
			// large read (compressed file data): straight into the caller's memory
			const size_t got = wzReadFile(b, out + done, static_cast<size_t>(rest));
			done += got;
			b->pos += got;
			break;
		}
		b->bufStart = b->pos;
		b->bufLen = wzReadFile(b, b->buf.data(), static_cast<size_t>(std::min<PHYSFS_uint64>(WZ_BUFIO_SIZE, b->length - b->pos)));
		if (b->bufLen == 0) { break; }
	}
	if (done == 0)
	{
		PHYSFS_setErrorCode(PHYSFS_ERR_IO);
		return -1;
	}
	return static_cast<PHYSFS_sint64>(done);
}

PHYSFS_sint64 wzBufWrite(PHYSFS_Io *, const void *, PHYSFS_uint64)
{
	PHYSFS_setErrorCode(PHYSFS_ERR_READ_ONLY);
	return -1;
}

int wzBufSeek(PHYSFS_Io *io, PHYSFS_uint64 offset)
{
	static_cast<WzBufferedIo *>(io->opaque)->pos = offset;   // as a native file: seeking past the end is allowed, reads then return 0
	return 1;
}

PHYSFS_sint64 wzBufTell(PHYSFS_Io *io)
{
	return static_cast<PHYSFS_sint64>(static_cast<WzBufferedIo *>(io->opaque)->pos);
}

PHYSFS_sint64 wzBufLength(PHYSFS_Io *io)
{
	return static_cast<PHYSFS_sint64>(static_cast<WzBufferedIo *>(io->opaque)->length);
}

PHYSFS_Io *wzBufDuplicate(PHYSFS_Io *io)
{
	PHYSFS_Io *dup = wzCreateBufferedIo(static_cast<WzBufferedIo *>(io->opaque)->path);
	if (dup == nullptr) { PHYSFS_setErrorCode(PHYSFS_ERR_IO); }
	return dup;
}

int wzBufFlush(PHYSFS_Io *)
{
	return 1;
}

void wzBufDestroy(PHYSFS_Io *io)
{
	WzBufferedIo *b = static_cast<WzBufferedIo *>(io->opaque);
	if (b->fp != WZ_NO_FILE) { wzCloseFile(b->fp); }
	delete b;
	delete io;
}

PHYSFS_Io *wzCreateBufferedIo(const std::string &path)
{
	WzRawFile fp = wzOpenReadBinary(path);
	if (fp == WZ_NO_FILE) { return nullptr; }
	const PHYSFS_sint64 len = wzFileLength(fp);
	if (len < 0)
	{
		wzCloseFile(fp);
		return nullptr;
	}
	WzBufferedIo *b = new WzBufferedIo();
	b->path = path;
	b->fp = fp;
	b->length = static_cast<PHYSFS_uint64>(len);
	b->fpPos = WZ_BUFIO_NOWHERE;
	b->buf.resize(WZ_BUFIO_SIZE);
	PHYSFS_Io *io = new PHYSFS_Io();
	io->version = 0;
	io->opaque = b;
	io->read = wzBufRead;
	io->write = wzBufWrite;
	io->seek = wzBufSeek;
	io->tell = wzBufTell;
	io->length = wzBufLength;
	io->duplicate = wzBufDuplicate;
	io->flush = wzBufFlush;
	io->destroy = wzBufDestroy;
	return io;
}
} // namespace

int WZ_PHYSFS_mountBuffered(const char *realPath, const char *mountPoint, int appendToPath)
{
	if (realPath == nullptr || !wzIsRegularFile(realPath))
	{
		return PHYSFS_mount(realPath, mountPoint, appendToPath);
	}
	if (PHYSFS_getMountPoint(realPath) != nullptr)
	{
		return 1;   // already in the search path (PHYSFS_mount succeeds without doing anything, too)
	}
	PHYSFS_Io *io = wzCreateBufferedIo(realPath);
	if (io == nullptr)
	{
		return PHYSFS_mount(realPath, mountPoint, appendToPath);
	}
	if (PHYSFS_mountIo(io, realPath, mountPoint, appendToPath) != 0)
	{
		return 1;   // PhysFS owns io now (destroyed on unmount)
	}
	io->destroy(io);
	// Not through the buffer: let PhysFS open it itself (a damaged archive fails there too, with PhysFS's own error)
	debug(LOG_WZ, "Buffered mount of %s failed (%s) - mounting it directly", realPath, PHYSFS_getErrorByCode(PHYSFS_getLastErrorCode()));
	return PHYSFS_mount(realPath, mountPoint, appendToPath);
}
