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

#include "graphicManagement.hpp"
#include "itemFinder.hpp"
#include "itemManager.hpp"
#include "itemUtils.hpp"
#include "tonccpy.h"
#include "townMapEditor.hpp"
#include <algorithm>
#include <cstdio>
#include <set>

extern bool touching(touchPosition touch, Structs::ButtonPos button);

#define TILE 3 // Size of a tile on the top map, so the whole town is 192x192.
#define PANEL_X 196
#define MARK_COLOR 0x40 // First palette entry of the group colors.
#define COLOR(r, g, b) (u16)((r) | (g) << 5 | (b) << 10 | 0x8000)

enum MainGroup { FruitTree, OtherTree, Flowers, DryFlowers, Weeds, Rocks, Buried, Dropped };

enum TreeGroup { NormalTree, CedarTree, MoneyTree, NormalStump, CedarStump, OtherStump };

/* The row of the main page each page is opened from. */
static constexpr int parentRow[] = { -1, FruitTree, OtherTree, Dropped };

/* Dropped items have more types than colors, but only a few of them are in a town. */
static constexpr u16 kindColors[] = {
	COLOR(8, 28, 31), COLOR(31, 28, 6), COLOR(31, 16, 28), COLOR(20, 31, 4), COLOR(31, 17, 2), COLOR(22, 11, 31),
	COLOR(31, 6, 6), COLOR(4, 26, 16), COLOR(10, 14, 31), COLOR(22, 24, 26), COLOR(27, 4, 24), COLOR(27, 14, 5)
};

/* The page that opens from a row of the main page, 0 if there is none. */
static int pageOf(int row) {
	for (int page = 1; page < (int)(sizeof(parentRow) / sizeof(parentRow[0])); page++) {
		if (parentRow[page] == row) return page;
	}

	return 0;
}

static int mainGroup(const Item &item, bool buried) {
	const ItemType type = item.itemtype();
	const u16 id = item.id();
	if (type == ItemType::Empty) return -1;
	if (buried || (id >= 0xD4 && id <= 0xE2) || id == 0xA6 || id == 0xFE) return Buried; // Planted turnips and fake buried spots have own IDs.
	if (FruitTrees::fruitOf(id) != -1) return FruitTree;
	if (id >= 0xFF && id <= 0x102) return OtherTree; // Special stumps.
	if (id >= 0x1000 && id < 0x5000) return Dropped; // Some of them have no type, like garbage and spoiled turnips.

	switch(type) {
		case ItemType::Tree:
			return OtherTree;

		case ItemType::Flower:
		case ItemType::WateredFlower:
			return Flowers;

		case ItemType::ParchedFlower:
			return DryFlowers;

		case ItemType::Weed:
			return Weeds;

		case ItemType::Rock:
		case ItemType::MoneyRock:
			return Rocks;

		case ItemType::Occupied:
		case ItemType::Building:
		case ItemType::Pattern:
		case ItemType::Invalid:
			return -1;

		default:
			return Dropped;
	}
}

/* Only for trees which don't grow fruit. */
static int treeGroup(u16 id) {
	if ((id >= 0x5C && id <= 0x61) || (id >= 0x6A && id <= 0x6D)) return CedarTree;
	if (id >= 0x57 && id <= 0x5B) return MoneyTree;
	if (id >= 0x2B && id <= 0x2E) return NormalStump;
	if (id >= 0x62 && id <= 0x65) return CedarStump;
	if (id >= 0xC7) return OtherStump; // Palm stumps, dead palm saplings and special stumps.

	return NormalTree;
}

/* Items are stored acre by acre, get the position in the whole town. */
static int townX(int tile) { return (tile / 256 % 4) * 16 + tile % 16; }
static int townY(int tile) { return (tile / 1024) * 16 + tile / 16 % 16; }

/* The outer acres are only the border. */
static int townAcre(int acre) { return 7 + (acre / 4) * 6 + acre % 4; }

ItemFinder::ItemFinder(std::unique_ptr<Town> &refTown, FruitCalculator::Settings &fruitSettings) : town(refTown), fruitSettings(fruitSettings) {
	this->groups[Main] = {
		{ Lang::get("FIND_FRUIT_TREES"), COLOR(31, 6, 6), false }, { Lang::get("FIND_OTHER_TREES"), COLOR(27, 14, 5), false },
		{ Lang::get("FIND_FLOWERS"), COLOR(31, 16, 28), false }, { Lang::get("FIND_DRY_FLOWERS"), COLOR(31, 28, 6), false },
		{ Lang::get("FIND_WEEDS"), COLOR(20, 31, 4), false }, { Lang::get("FIND_ROCKS"), COLOR(22, 24, 26), false },
		{ Lang::get("FIND_BURIED"), COLOR(22, 11, 31), false }, { Lang::get("FIND_DROPPED"), COLOR(8, 28, 31), false }
	};

	this->groups[Fruits] = {
		{ Lang::get("FRUIT_APPLE"), COLOR(31, 5, 5), true }, { Lang::get("FRUIT_ORANGE"), COLOR(31, 17, 2), true },
		{ Lang::get("FRUIT_PEAR"), COLOR(20, 31, 6), true }, { Lang::get("FRUIT_PEACH"), COLOR(31, 20, 23), true },
		{ Lang::get("FRUIT_CHERRY"), COLOR(27, 4, 24), true }, { Lang::get("FRUIT_COCONUT"), COLOR(26, 19, 11), true }
	};

	this->groups[Trees] = {
		{ Lang::get("FIND_NORMAL_TREES"), COLOR(27, 14, 5), true }, { Lang::get("FIND_CEDAR_TREES"), COLOR(4, 28, 20), true },
		{ Lang::get("FIND_MONEY_TREES"), COLOR(31, 28, 6), true }, { Lang::get("FIND_NORMAL_STUMPS"), COLOR(31, 22, 15), true },
		{ Lang::get("FIND_CEDAR_STUMPS"), COLOR(18, 30, 29), true }, { Lang::get("FIND_OTHER"), COLOR(22, 11, 31), true }
	};

	this->scan();
}

/* Get the group of a dropped item, one is added for every type that is found. */
int ItemFinder::kindOf(u16 id) {
	const auto known = this->kinds.find(id);
	if (known != this->kinds.end()) return known->second;

	const std::string name = ItemUtils::getCategory(id);
	std::vector<Group> &ground = this->groups[Ground];
	int kind = 0;
	while (kind < (int)ground.size() && ground[kind].name != name) kind++;

	if (kind == (int)ground.size()) ground.push_back({ name, kindColors[kind % (sizeof(kindColors) / sizeof(kindColors[0]))], true });
	return this->kinds[id] = kind;
}

/* Sort all items of the town into the groups. */
void ItemFinder::scan() {
	std::set<u16> dropped; // Sorted, so the types are always in the same order.

	for (int i = 0; i < 4096; i++) {
		const std::unique_ptr<Item> item = this->town->item(i);
		const u16 id = this->ids[i] = item->id();
		const int main = mainGroup(*item, this->town->itemBuried(i));

		this->group[Main][i] = main;
		this->group[Fruits][i] = FruitTrees::fruitOf(id);
		this->group[Trees][i] = main == OtherTree ? treeGroup(id) : -1;
		if (main == Dropped) dropped.insert(id);
	}

	for (u16 id : dropped) this->kindOf(id);
	for (int i = 0; i < 4096; i++) this->group[Ground][i] = this->group[Main][i] == Dropped ? this->kindOf(this->ids[i]) : -1;

	for (int p = 0; p < PageAmount; p++) {
		for (Group &g : this->groups[p]) g.found = 0;

		for (int i = 0; i < 4096; i++) {
			if (this->group[p][i] != -1) this->groups[p][this->group[p][i]].found++;
		}
	}
}

std::string ItemFinder::rowName(int row) const {
	if (row < this->groupAmount()) return this->groups[this->page][row].name;
	return Lang::get(this->page == Fruits ? "FIND_CALCULATOR" : "FIND_ALL");
}

/* How many items all groups of the page have together. */
int ItemFinder::pageTotal() const {
	int total = 0;
	for (const Group &g : this->groups[this->page]) total += g.found;

	return total;
}

void ItemFinder::scrollToSelected() {
	int &scroll = this->scroll[this->page];
	scroll = std::min(std::max(scroll, this->selected() - VisibleRows + 1), this->selected());
}

/* Get all tiles of the selected group. */
void ItemFinder::findSpots() {
	this->spots.clear();

	for (int i = 0; i < 4096; i++) {
		if (this->matches(this->group[this->page][i])) this->spots.push_back(i);
	}
}

/* The selected group flashes, only its color is changed for that. */
void ItemFinder::setColors(bool flash) const {
	u16 *topColors = palettePointer(true), *bottomColors = palettePointer(false);

	for (int i = 0; i < this->groupAmount(); i++) {
		const u16 color = this->groups[this->page][i].color;
		bottomColors[MARK_COLOR + i] = color;
		topColors[MARK_COLOR + i] = (flash && !this->locating && this->matches(i)) ? COLOR(31, 31, 31) : color;
	}
}

/* The town in darker colors, so the marks stand out. */
void ItemFinder::DrawMap(void) const {
	for (int i = 0; i < 16; i++) {
		Image image = loadImage("/graphics/acres/" + std::to_string(this->town->acre(townAcre(i))->id()) + ".gfx");
		if (image.bitmap.empty()) continue;

		for (u16 &c : image.palette) c = COLOR((c & 31) * 3 / 10, (c >> 5 & 31) * 3 / 10, (c >> 10 & 31) * 3 / 10);
		drawImageScaled((i % 4) * 16 * TILE, (i / 4) * 16 * TILE, TILE / 2.0f, TILE / 2.0f, image, true, false, 0x20); // Acre images have 2 pixels per tile.
	}
}

void ItemFinder::DrawMarks(void) const {
	u8 *screen = gfxPointer(true, true);

	for (int i = 0; i < 4096; i++) {
		const int g = this->group[this->page][i];
		if (!this->visible(g)) continue;

		/* drawRectangle can't be used here, it only works at even positions. */
		for (int y = 0; y < TILE; y++) toncset(screen + (townY(i) * TILE + y) * 256 + townX(i) * TILE, MARK_COLOR + g, TILE);
	}

	if (this->locating) {
		const int tile = this->spots[this->spot], x = townX(tile) * TILE, y = townY(tile) * TILE;
		drawOutline((tile / 256 % 4) * 16 * TILE, (tile / 1024) * 16 * TILE, 16 * TILE, 16 * TILE, WHITE, true, true);

		/* Box around the tile, it stays on the screen at the edges. */
		const int left = std::max(1, x - 3), top = std::max(0, y - 3), right = x + TILE + 3, bottom = std::min(192, y + TILE + 3);
		drawOutline(left, top, right - left, bottom - top, RED, true, true);
		drawOutline(left + 1, top + 1, right - left - 2, bottom - top - 2, RED, true, true);
	}
}

/* The numbers next to the map. */
void ItemFinder::DrawPanel(void) const {
	int y = 4;
	const auto line = [&y](const std::string &label, const std::string &value) {
		printTextMaxW(label, 58, 1, PANEL_X, y, true, true);
		printTextMaxW(value, 58, 1, PANEL_X, y + 14, true, true);
		y += 36;
	};

	if (this->locating) {
		const int tile = this->spots[this->spot];
		line(this->rowName(this->selected()), std::to_string(this->spot + 1) + " / " + std::to_string(this->spots.size()));
		line(Lang::get("FIND_ACRE"), std::to_string(tile / 256 % 4 + 1) + " | " + std::to_string(tile / 1024 + 1));
		line(Lang::get("FIND_TILE"), std::to_string(tile % 16 + 1) + " | " + std::to_string(tile / 16 % 16 + 1));
		return;
	}

	if (this->selected() < this->groupAmount()) line(this->rowName(this->selected()), std::to_string(this->groups[this->page][this->selected()].found));
	if (this->page != Main) line(Lang::get(this->page == Fruits ? "FIND_ALL_TREES" : "FIND_ALL"), std::to_string(this->pageTotal()));
}

void ItemFinder::DrawList(void) const {
	const int first = this->scroll[this->page], rows = this->rowAmount();
	printTextCentered(this->page == Main ? Lang::get("ITEM_FINDER") : this->groups[Main][parentRow[this->page]].name, 0, 2, false, true);

	for (int i = first; i < std::min(first + VisibleRows, rows); i++) {
		const Structs::ButtonPos pos = this->rowPos(i);
		drawRectangle(pos.x, pos.y, pos.w, pos.h, DARK_GRAY, false, true);
		printTextMaxW(this->rowName(i), 156, 1, pos.x + 26, pos.y + 1, false, true);

		if (i < this->groupAmount()) {
			/* The box is also the legend of the map. */
			drawOutline(pos.x + 6, pos.y + 3, 12, 12, WHITE, false, true);
			if (this->groups[this->page][i].kept) drawRectangle(pos.x + 8, pos.y + 5, 8, 8, MARK_COLOR + i, false, true);
			else drawRectangle(pos.x + 10, pos.y + 7, 4, 4, MARK_COLOR + i, false, true);

			printText(std::to_string(this->groups[this->page][i].found), pos.x + 190, pos.y + 1, false, true);

		} else if (this->page != Fruits) {
			printText(std::to_string(this->pageTotal()), pos.x + 190, pos.y + 1, false, true);
		}

		/* These rows open another list or screen. */
		if (this->page == Main ? pageOf(i) != 0 : (this->page == Fruits && i == this->groupAmount())) printText(">", pos.x + 226, pos.y + 1, false, true);

		if (i == this->selected()) {
			drawOutline(pos.x, pos.y, pos.w, pos.h, RED, false, true);
			drawOutline(pos.x + 1, pos.y + 1, pos.w - 2, pos.h - 2, RED, false, true);
		}
	}

	/* Scrollbar. */
	if (rows > VisibleRows) {
		const int height = VisibleRows * 18;
		drawRectangle(250, 22, 4, height, DARKERER_GRAY, false, true);
		drawRectangle(250, 22 + first * height / rows, 4, VisibleRows * height / rows, LIGHT_GRAY, false, true);
	}

	printTextCenteredMaxW(Lang::get(this->page == Main ? "FIND_CONTROLS" : "FIND_FRUIT_CONTROLS"), 224, 1, -12, 174, false, true);
}

/* The acre of the found tile. */
void ItemFinder::DrawSpotAcre(void) const {
	GraphicManagement::DrawAcre(this->town->acre(townAcre(this->spots[this->spot] / 256))->id(), 10, 10, 5, 5, false, false);
}

/* The items of the acre, like in the Town Map Editor. */
void ItemFinder::DrawSpot(void) const {
	const int tile = this->spots[this->spot];

	for (int i = 0; i < 256; i++) {
		const int x = 10 + i % 16 * 10, y = 10 + i / 16 * 10, index = tile / 256 * 256 + i;
		const int g = this->group[this->page][index];

		drawRectangle(x, y, 10, 10, this->matches(g) ? MARK_COLOR + g : ItemManager::getColor(this->town->item(index)->itemtype()), false, true);
		drawOutline(x, y, 10, 10, BLACK, false, true);
	}

	const int x = 10 + tile % 16 * 10, y = 10 + tile / 16 % 16 * 10;
	drawOutline(x - 2, y - 2, 14, 14, RED, false, true);
	drawOutline(x - 1, y - 1, 12, 12, RED, false, true);

	this->DrawSpotInfo();
}

/* Print a text in multiple lines, words that are too long get squeezed. Returns the position below it. */
static int printWrapped(const std::string &text, int x, int y, int w, int maxLines) {
	std::string line;
	size_t pos = 0;

	for (int i = 0; i < maxLines && pos < text.size(); i++) {
		line.clear();

		while (pos < text.size()) {
			size_t end = text.find(' ', pos);
			if (end == std::string::npos) end = text.size();

			/* The last line gets everything that's left. */
			const std::string longer = line + (line.empty() ? "" : " ") + text.substr(pos, end - pos);
			if (!line.empty() && i < maxLines - 1 && getTextWidth(longer) > w) break;

			line = longer;
			pos = std::min(end + 1, text.size());
		}

		printTextMaxW(line, w, 1, x, y, false, true);
		y += 15;
	}

	return y;
}

/* What the found item is, next to the acre. */
void ItemFinder::DrawSpotInfo(void) const {
	const u16 id = this->ids[this->spots[this->spot]];
	std::string name = ItemUtils::getName(id);

	if (name == "???") {
		char hex[16];
		snprintf(hex, sizeof(hex), "??? (0x%04X)", id);
		name = hex;
	}

	printText(Lang::get("FIND_ITEM_TYPE"), 175, 8, false, true);
	int y = printWrapped(ItemUtils::getCategory(id), 175, 23, 79, 2);
	printText(Lang::get("FIND_ITEM"), 175, y + 5, false, true);
	printWrapped(name, 175, y + 20, 79, 4);
	printText(Lang::get("FIND_SPOT_CONTROLS"), 175, 142, false, true);
}

void ItemFinder::Draw(void) const {
	this->setColors(false);

	Gui::DrawTop(false);
	this->DrawMap();
	this->DrawMarks();
	this->DrawPanel();

	Gui::DrawBottom(!this->locating);
	if (this->locating) {
		this->DrawSpotAcre();
		this->DrawSpot();

	} else {
		this->DrawList();
	}
}

/* Only redraws the marks and texts, the map below them stays. */
void ItemFinder::update() {
	this->frame = 0;
	this->scrollToSelected();

	drawSmooth([this] {
		this->setColors(false);

		redrawLayer(true, [this] {
			this->DrawMarks();
			this->DrawPanel();
		});

		redrawLayer(false, [this] {
			if (this->locating) this->DrawSpot();
			else this->DrawList();
		});
	});
}

void ItemFinder::openCalculator() {
	this->childOpen = true;
	Gui::setScreen(std::make_unique<FruitCalculator>(*this->town, this->fruitSettings));
	Gui::DrawScreen();
}

/* Open the Town Map Editor at the found tile. */
void ItemFinder::openEditor() {
	this->childOpen = true;
	Gui::setScreen(std::make_unique<TownMapEditor>(this->town, this->spots[this->spot]));
	Gui::DrawScreen();
	updateOam();
}

/* Another screen was closed, so the items could be different now. */
void ItemFinder::returned() {
	this->childOpen = false;
	Gui::showPointer(false); // The other screens show it when they close.
	updateOam();

	if (!this->locating) return; // The calculator doesn't change anything.

	const int tile = this->spots[this->spot];
	this->scan();
	this->findSpots();

	if (this->spots.empty()) {
		this->locating = false;

	} else {
		/* Stay at the tile, or go to the next one if the item is gone. */
		const auto it = std::lower_bound(this->spots.begin(), this->spots.end(), tile);
		this->spot = it == this->spots.end() ? 0 : it - this->spots.begin();
	}

	Gui::DrawScreen();
}

void ItemFinder::Logic(u16 hDown, touchPosition touch) {
	if (this->childOpen) this->returned();

	this->frame++;
	this->setColors(this->frame / 20 % 2);

	if (this->locating) this->SpotLogic(hDown);
	else this->ListLogic(hDown, touch);
}

void ItemFinder::ListLogic(u16 hDown, touchPosition touch) {
	const u16 held = keysDownRepeat();
	const int row = this->selected();

	if (hDown & KEY_B) {
		if (this->page != Main) {
			this->page = Main;
			this->update();
			return;
		}

		Gui::screenBack();
		Gui::DrawScreen();
		Gui::showPointer(true);
		updatePointer = true;
		return;
	}

	if (hDown & KEY_A) {
		if (this->page == Main && pageOf(row) != 0) {
			if (pageOf(row) == Ground && this->groups[Ground].empty()) return; // Nothing to list.

			this->page = pageOf(row);
			this->update();
			return;
		}

		if (this->page == Fruits && row == this->groupAmount()) {
			this->openCalculator();
			return;
		}

		this->findSpots();
		if (!this->spots.empty()) {
			this->spot = 0;
			this->locating = true;
			drawSmooth([this] {
				Gui::DrawBottom(false);
				this->DrawSpotAcre();
				this->update();
			});
		}

		return;
	}

	/* Keep the group on the map or not. */
	if ((hDown & KEY_X) && row < this->groupAmount()) {
		this->groups[this->page][row].kept = !this->groups[this->page][row].kept;
		this->update();
		return;
	}

	/* Touching a row selects it, touching it again keeps it on the map. */
	if (hDown & KEY_TOUCH) {
		const int first = this->scroll[this->page];

		for (int i = first; i < std::min(first + VisibleRows, this->rowAmount()); i++) {
			if (!touching(touch, this->rowPos(i))) continue;

			if (i == row && i < this->groupAmount()) this->groups[this->page][i].kept = !this->groups[this->page][i].kept;
			this->selection[this->page] = i;
			this->update();
			return;
		}
	}

	if ((held & KEY_DOWN) && row < this->rowAmount() - 1) {
		this->selection[this->page]++;
		this->update();

	} else if ((held & KEY_UP) && row > 0) {
		this->selection[this->page]--;
		this->update();
	}
}

/* Go to another found tile. */
void ItemFinder::moveSpot(int amount) {
	const int total = this->spots.size(), oldAcre = this->spots[this->spot] / 256;
	this->spot = (this->spot + amount + total) % total;

	drawSmooth([&] {
		if (this->spots[this->spot] / 256 != oldAcre) this->DrawSpotAcre();
		this->update();
	});
}

void ItemFinder::SpotLogic(u16 hDown) {
	const u16 held = keysDownRepeat();

	if (hDown & KEY_B) {
		this->locating = false;
		drawSmooth([this] {
			Gui::DrawBottom(true);
			this->update();
		});
		return;
	}

	if (hDown & KEY_A) {
		this->openEditor();
		return;
	}

	if (held & (KEY_RIGHT | KEY_R)) this->moveSpot(1);
	else if (held & (KEY_LEFT | KEY_L)) this->moveSpot(-1);
}
