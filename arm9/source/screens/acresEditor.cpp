/*
*   This file is part of WildEdit
*   Copyright (C) 2020-2021 Universal-Team
*
*   This program is free software: you can redistribute it and/or modify
*   it under the terms of the GNU General Public License as published by
*   the Free Software Foundation, either version 3 of the License, or
*   (at your option) any later version.
*
*   This program is distributed in the hope that it will be useful,
*   but WITHOUT ANY WARRANTY; without even the implied warranty of
*   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*   GNU General Public License for more details.
*
*   You should have received a copy of the GNU General Public License
*   along with this program.  If not, see <http://www.gnu.org/licenses/>.
*
*   Additional Terms 7.b and 7.c of GPLv3 apply to this file:
*       * Requiring preservation of specified reasonable legal notices or
*         author attributions in that material or in the Appropriate Legal
*         Notices displayed by works containing it.
*       * Prohibiting misrepresentation of the origin of that material,
*         or requiring that modified versions of such material be marked in
*         reasonable ways as different from the original version.
*/

#include "msg.hpp"
#include "acresEditor.hpp"
#include <algorithm>

extern bool touching(touchPosition touch, Structs::ButtonPos button);

AcresEditor::AcresEditor(std::unique_ptr<Town> &refTown) : town(refTown) {
	/* Get Acres. */
	for (int i = 0; i < 36; i++) {
		this->acres[i] = refTown->acre(i);

		this->saveAcres[i] = maxSpriteSub + i;
		this->saveAcres[i] = initSprite(false, SpriteSize_32x32, this->saveAcres[i]);
		prepareSprite(this->saveAcres[i], false, MapPos[i].x, MapPos[i].y, 0);
		setSpriteVisibility(this->saveAcres[i], false, true);
		fillSpriteImage(this->saveAcres[i], false, 32, 0, 0, this->acreImage(this->acres[i]->id()));
	}
}

AcresEditor::~AcresEditor() {
	/* Free allocated acres. */
	for (int i = 0; i < 36; i++) {
		if (spritesSub[this->saveAcres[i]].gfx) {
			oamFreeGfx(&oamSub, spritesSub[this->saveAcres[i]].gfx);
			setSpriteVisibility(this->saveAcres[i], false, false);
		}
	}

	updateOam();
}

void AcresEditor::reloadSaveAcre(int acre) {
	fillSpriteImage(this->saveAcres[acre], false, 32, 0, 0, this->acreImage(this->acres[acre]->id()));
	oamUpdate(&oamSub);
}

/* Get an acre image, it's only loaded from the ROM the first time. */
const Image &AcresEditor::acreImage(int id) const {
	static const Image empty = { 0, 0, {}, {}, 0 };
	if (id < 0 || id >= AcreInfo::Amount) return empty;

	if (this->images[id].bitmap.empty()) this->images[id] = loadImage("/graphics/acres/" + std::to_string(id) + ".gfx");
	return this->images[id];
}

#define BROWSER_ROWS 4
#define BROWSER_Y 22
#define BROWSER_ROW_HEIGHT 37

/* Draw the visible acres. This is on the lower layer, so moving the cursor doesn't need to redraw it. */
void AcresEditor::DrawPage(void) const {
	Gui::DrawTop(true);

	const int cols = this->columns();
	for (int i = 0; i < BROWSER_ROWS * cols; i++) {
		const int index = this->scroll * cols + i;
		if (index >= (int)this->shown.size()) break;

		const int id = this->shown[index];
		const int x = this->listView ? 4 + (i % cols) * 126 : 20 + (i % cols) * 36;
		const int y = BROWSER_Y + (i / cols) * BROWSER_ROW_HEIGHT;
		drawImage(x, y, this->acreImage(id), true, false, 0x20);

		if (this->listView) {
			printTextMaxW(AcreInfo::name(id), 82, 1, x + 36, y, true, false);
			printTextMaxW(Lang::get("ACRE_ID") + std::to_string(id), 82, 1, x + 36, y + 16, true, false);
		}
	}

	/* Scrollbar. */
	const int rows = ((int)this->shown.size() + cols - 1) / cols;
	if (rows > BROWSER_ROWS) {
		drawRectangle(252, 20, 4, 152, DARKERER_GRAY, true, false);
		drawRectangle(252, 20 + this->scroll * 152 / rows, 4, std::max(4, BROWSER_ROWS * 152 / rows), LIGHT_GRAY, true, false);
	}
}

/* Draw the text and the cursor. */
void AcresEditor::DrawTop(void) const {
	const int index = this->shownIndex(), cols = this->columns();

	printTextMaxW(AcreInfo::filterName(this->filter) + " " + std::to_string(index + 1) + "/" + std::to_string(this->shown.size()), 116, 1, 4, 2, true, true);
	printTextMaxW(AcreInfo::name(this->selectedAcre) + " (" + std::to_string(this->selectedAcre) + ")", 126, 1, 126, 2, true, true);
	printTextCenteredMaxW(Lang::get(!this->browsing ? "ACRE_MAP_CONTROLS" : (this->listView ? "ACRE_BROWSE_LIST" : "ACRE_BROWSE_GRID")), 250, 1, 0, 174, true, true);

	/* Red while the top screen has control. */
	const u8 color = this->browsing ? RED : LIGHT_GRAY;
	const int column = index % cols, row = index / cols - this->scroll;
	const int x = this->listView ? 4 + column * 126 : 20 + column * 36;
	const int y = BROWSER_Y + row * BROWSER_ROW_HEIGHT;
	const int w = this->listView ? 120 : 32;
	drawOutline(x - 2, y - 2, w + 4, 36, color, true, true);
	drawOutline(x - 1, y - 1, w + 2, 34, color, true, true);
}

void AcresEditor::Draw(void) const {
	this->DrawPage();
	this->DrawTop();
	Gui::DrawBottom(false);
}

void AcresEditor::updateTop(bool page) {
	drawSmooth([&] {
		if (page) this->DrawPage();
		Gui::clearScreen(true, true);
		this->DrawTop();
	});
}

int AcresEditor::shownIndex() const {
	const auto it = std::find(this->shown.begin(), this->shown.end(), this->selectedAcre);

	return it == this->shown.end() ? 0 : it - this->shown.begin();
}

/* Scroll so the selected acre is visible. Returns true if the page changed. */
bool AcresEditor::scrollToSelected() {
	const int row = this->shownIndex() / this->columns(), oldScroll = this->scroll;

	if (row < this->scroll) this->scroll = row;
	else if (row >= this->scroll + BROWSER_ROWS) this->scroll = row - BROWSER_ROWS + 1;

	return this->scroll != oldScroll;
}

/* Select an acre by its ID. Shows all acres if the filter would hide it. */
void AcresEditor::selectAcre(u8 id) {
	if (id >= AcreInfo::Amount) return;

	const bool hidden = !AcreInfo::matches(id, this->filter);
	this->selectedAcre = id;

	if (hidden) this->setFilter(AcreInfo::All);
	else this->updateTop(this->scrollToSelected());
}

/* Every filter matches at least one acre, so the list is never empty. */
void AcresEditor::setFilter(AcreInfo::Filter newFilter) {
	this->filter = newFilter;
	this->shown = AcreInfo::list(newFilter);
	this->selectedAcre = this->shown[this->shownIndex()]; // The first one, if the old one is hidden now.
	this->scroll = 0;
	this->scrollToSelected();
	this->updateTop(true);
}

/* Move the control between the top and bottom screen. */
void AcresEditor::setBrowsing(bool enable) {
	this->browsing = enable;
	this->previousAcre = this->selectedAcre;
	Gui::showPointer(!enable);
	updateOam();
	this->updateTop(false);
}

void AcresEditor::moveSelection(int amount) {
	const int cols = this->columns(), last = this->shown.size() - 1;
	int index = this->shownIndex() + amount;

	/* Moving down into a shorter last row selects its last acre. */
	if (index > last && (index - amount) / cols < last / cols) index = last;
	if (index < 0 || index > last) return;

	this->selectedAcre = this->shown[index];
	this->updateTop(this->scrollToSelected());
}

/* Select the touched acre of the map. */
bool AcresEditor::touchMap(touchPosition touch) {
	for (int i = 0; i < 36; i++) {
		if (touching(touch, MapPos[i])) {
			this->Selection = i;
			updatePointer = true;
			return true;
		}
	}

	return false;
}

void AcresEditor::Logic(u16 hDown, touchPosition touch) {
	if (this->browsing) this->BrowseLogic(hDown, touch);
	else this->MapLogic(hDown, touch);
}

/* Choose an acre on the top screen. */
void AcresEditor::BrowseLogic(u16 hDown, touchPosition touch) {
	const u16 held = keysDownRepeat();

	/* Use the selected acre. */
	if ((hDown & KEY_A) || ((hDown & KEY_TOUCH) && this->touchMap(touch))) {
		this->setBrowsing(false);
		return;
	}

	/* Go back to the acre from before. */
	if (hDown & KEY_B) {
		const u8 previous = this->previousAcre;
		this->setBrowsing(false);
		this->selectAcre(previous);
		return;
	}

	/* Switch between grid and list. */
	if (hDown & KEY_Y) {
		this->listView = !this->listView;
		this->scroll = 0;
		this->scrollToSelected();
		this->updateTop(true);
		return;
	}

	if (hDown & (KEY_L | KEY_R)) {
		const int step = (hDown & KEY_R) ? 1 : AcreInfo::FilterAmount - 1;
		this->setFilter((AcreInfo::Filter)((this->filter + step) % AcreInfo::FilterAmount));
		return;
	}

	if (held & KEY_RIGHT) this->moveSelection(1);
	else if (held & KEY_LEFT) this->moveSelection(-1);
	else if (held & KEY_DOWN) this->moveSelection(this->columns());
	else if (held & KEY_UP) this->moveSelection(-this->columns());
}

/* Place acres on the bottom screen. */
void AcresEditor::MapLogic(u16 hDown, touchPosition touch) {
	u16 held = keysDownRepeat();
	if (updatePointer) Gui::pointerUpdate(MapPos[this->Selection].x+14, MapPos[this->Selection].y+14);

	if (hDown & KEY_B) {
		Gui::screenBack();
		setSpriteVisibility(Gui::saveID, false, true);
		Gui::DrawScreen();
		updatePointer = true;
		return;
	}

	/* Choose an acre on the top screen. */
	if (hDown & KEY_X) {
		this->setBrowsing(true);
		return;
	}

	/* Set current Acre. */
	if ((hDown & KEY_A) && Msg::checkEditing()) {
		this->acres[this->Selection]->id(this->selectedAcre);
		this->reloadSaveAcre(this->Selection);
	}

	/* Display current Acre on Top. */
	if (hDown & KEY_Y) {
		this->selectAcre(this->acres[this->Selection]->id());
	}

	if (hDown & KEY_TOUCH) this->touchMap(touch);

	if (held & KEY_RIGHT) {
		if (this->Selection < 35) {
			this->Selection++;
			updatePointer = true;
		}
	}

	if (held & KEY_LEFT) {
		if (this->Selection > 0) {
			this->Selection--;
			updatePointer = true;
		}
	}

	if (held & KEY_UP) {
		if (this->Selection > 5) {
			this->Selection -= 6;
			updatePointer = true;
		}
	}

	if (held & KEY_DOWN) {
		if (this->Selection < 30) {
			this->Selection += 6;
			updatePointer = true;
		}
	}

	/* Previous / Next acre of the filter. */
	if (held & KEY_L) this->moveSelection(-1);
	if (held & KEY_R) this->moveSelection(1);
}
