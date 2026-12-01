// SPDX-License-Identifier: GPL-2.0-or-later
//
// Forschungsbaum im Flotten-Stil (Entwurf "Forschung"): 8 Kategorien mit Unterbereichen,
// 4 Stufen von frueh bis spaet, Detailspalte mit Voraussetzungen und "Ganzen Weg erforschen",
// Laborleiste, Suche und Filter. Ersetzt im Spiel die alte Punkt-Grafik.

#ifndef __INCLUDED_SRC_RESEARCHTREE_MODRESEARCHVIEW_H__
#define __INCLUDED_SRC_RESEARCHTREE_MODRESEARCHVIEW_H__

#include "lib/widget/widget.h"
#include "researchtreelayout.h"

#include <memory>

class WzModResearchView : public WIDGET
{
public:
	WzModResearchView();
	~WzModResearchView() override;

	static std::shared_ptr<WzModResearchView> make(const ResearchTreeContext& context);

	/// Esc: erst Suche leeren / Auswahl aufheben; false = nichts mehr zurueckzunehmen (Fenster schliessen)
	bool backOut();
	void focusSearch();

	void display(int xOffset, int yOffset) override;
	void run(W_CONTEXT *psContext) override;
	void clicked(W_CONTEXT *psContext, WIDGET_KEY key) override;
	void released(W_CONTEXT *psContext, WIDGET_KEY key) override;
	std::shared_ptr<WIDGET> findMouseTargetRecursive(W_CONTEXT *psContext, WIDGET_KEY key, bool wasPressed) override;
	void geometryChanged() override;

	struct Impl;

private:
	std::unique_ptr<Impl> m_impl;
};

/// Forschungsziele ("Ganzen Weg erforschen"): freie Labore holen sich selbststaendig den naechsten Schritt
namespace modresearchgoals
{
void tick();
}

#endif // __INCLUDED_SRC_RESEARCHTREE_MODRESEARCHVIEW_H__
