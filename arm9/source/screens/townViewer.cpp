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

#include "acreInfo.hpp"
#include "graphicManagement.hpp"
#include "saveUtils.hpp"
#include "tonccpy.h"
#include "townViewer.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

/* The models are already bent, because the town is a roll in the game. An acre is 32 units wide. */
static constexpr float Radius = 31.375f, RowAngle = 1.02156f; // 58.5 degrees.
static constexpr float FieldOfView = 40.0f, Near = 2.0f, Far = 250.0f;

/* The zoom levels. Side and south is how close the camera can get to the edges, so the end of the land isn't visible. */
static constexpr struct { float distance, pitch, side, south, speed; } cameras[] = {
	{ 18, 0.74f, 37, 157, 0.4f }, { 28, 0.80f, 37, 157, 0.65f }, { 42, 0.86f, 36, 156, 1 }, { 62, 0.90f, 46, 148, 1 }, { 88, 0.98f, 58, 138, 1 }
};

/* From how high above the ground the camera can look at trees and buildings, in radians. They are leaned back if it's more.
	Trees are almost flat and would be very thin from above, buildings have no walls on the back. */
static constexpr float MaxTreeAngle = 0.95f, MaxBuildingAngle = 1.35f;

/* The 3D chip can't draw more at once. Stop a bit earlier, because it's still busy with the last models when this is checked. */
static constexpr int MaxPolygons = 2048 - 150, MaxPoints = 6144 - 450;

/* The map on the bottom screen. */
static constexpr int MapX = 8, MapY = 24, MapAcre = 24, MapSize = 6 * MapAcre, MarkerSize = 16;

TownViewer::TownViewer(const std::unique_ptr<Town> &refTown) {
	for (int i = 0; i < Size * Size; i++) this->acres[i] = refTown->acre(i)->id();
	this->grass = refTown->grasstype() % 3;

	this->date = TownDate::today();
}

TownViewer::~TownViewer() { this->stop(); }

TownViewer::Result TownViewer::load() {
	if (!this->rom.find()) return Result::NoDump;

	for (int i = 0; i < Size * Size; i++) {
		if (!this->loadAcre(i)) return Result::BadDump;
	}

	this->start();
	if (!this->loadDate(this->date)) {
		this->stop();
		return Result::BadDump;
	}

	return Result::Ok;
}

/* Load the model of an acre and what kind of ground it has. */
bool TownViewer::loadAcre(int index) {
	const int id = this->acres[index];
	for (int i = 0; i < index; i++) {
		if (this->acres[i] == id) {
			this->ground[index] = this->ground[i];
			return true;
		}
	}

	char path[32];
	snprintf(path, sizeof(path), "/bg/a%d/%04x.arc", id / 16, id);

	bool found = false;
	for (std::vector<u8> &file : GameRom::unpack(this->rom.read(path))) {
		if (file.size() > 4 && std::equal(file.begin(), file.begin() + 4, "BMD0")) {
			found = this->land[id].model.load(file);

		} else if (file.size() == 384) { // A byte for each tile, the rest isn't needed.
			file.resize(256);
			this->ground[index] = std::move(file);
		}
	}

	return found;
}

/* Make the 3D picture darker or go back to normal. */
static void fade(bool dark) {
	for (int i = 2; i <= 16; i += 2) {
		swiWaitForVBlank();
		setBrightness(1, dark ? -i : i - 16);
	}
}

/* Load everything that's different on another date and show it. The old picture stays until it's ready. */
bool TownViewer::loadDate(int newDate) {
	char path[40];
	snprintf(path, sizeof(path), "/bg/ct%d/grd_set%d%c.nsbtx", this->grass, this->grass, TownDate::ground(newDate));

	NitroTextures set;
	if (!set.load(this->rom.read(path))) return false;

	const auto memory = std::make_unique<TextureMemory>();
	std::map<int, Mesh> looks;
	for (const auto &entry : this->land) {
		Mesh &look = looks[entry.first];

		for (const NitroModel::Part &part : entry.second.model.parts) {
			u32 texture, palette;
			if (!memory->addTexture(set, part.texture, texture) || !memory->addPalette(set, part.palette, texture, palette)) return false;

			look.textures.push_back(texture | part.textureFlags);
			look.palettes.push_back(palette);
		}
	}

	auto newObjects = std::make_unique<TownObjects>();
	newObjects->load(this->rom, *memory, *save, this->ground, newDate);

	const bool first = !this->objects;
	if (!first) fade(true);

	swiWaitForVBlank();
	memory->copy();
	for (auto &entry : this->land) {
		entry.second.textures = std::move(looks[entry.first].textures);
		entry.second.palettes = std::move(looks[entry.first].palettes);
	}
	this->objects = std::move(newObjects);
	this->date = newDate;

	/* Show it once the new picture is ready. */
	this->DrawScene();
	swiWaitForVBlank();
	swiWaitForVBlank();
	if (!first) fade(false);
	return true;
}

void TownViewer::show() { REG_DISPCNT = (this->oldTop & ~DISPLAY_SPR_ACTIVE) | ENABLE_3D | DISPLAY_BG0_ACTIVE; }

/* Prepare the 3D mode of the top screen. The memory of the sprites is used for the textures until stop. */
void TownViewer::start() {
	this->oldTop = REG_DISPCNT;
	this->oldBottom = REG_DISPCNT_SUB;
	this->active = true;

	/* Nothing else keeps sprites on the top screen while this one is open, the bottom ones are needed again. */
	this->sprites.resize(128 * 1024);
	REG_DISPCNT_SUB = this->oldBottom & ~DISPLAY_SPR_ACTIVE;
	REG_DISPCNT = this->oldTop & ~DISPLAY_SPR_ACTIVE;
	vramSetBankD(VRAM_D_LCD);
	tonccpy(this->sprites.data(), VRAM_D, this->sprites.size());

	glInit();
	glEnable(GL_TEXTURE_2D | GL_BLEND);
	glClearColor(13, 20, 29, 31);
	glClearPolyID(63);
	glClearDepth(GL_MAX_DEPTH);
	glViewport(0, 0, 255, 191);

	BGCTRL[0] = BG_PRIORITY(3); // Above the background, but below the texts.
}

/* Go back to how everything was before start. */
void TownViewer::stop() {
	if (!this->active) return;
	this->active = false;

	swiWaitForVBlank();
	REG_DISPCNT = this->oldTop;

	vramSetBankB(VRAM_B_MAIN_SPRITE);
	vramSetBankE(VRAM_E_LCD);
	vramSetBankD(VRAM_D_LCD);
	tonccpy(VRAM_D, this->sprites.data(), this->sprites.size());
	vramSetBankD(VRAM_D_SUB_SPRITE);
	REG_DISPCNT_SUB = this->oldBottom;
}

void TownViewer::Draw(void) const {
	Gui::DrawTop(false);
	Gui::DrawBottom(true);

	for (int i = 0; i < Size * Size; i++) {
		GraphicManagement::DrawAcre(this->acres[i], MapX + (i % Size) * MapAcre, MapY + (i / Size) * MapAcre, MapAcre / 32.0f, MapAcre / 32.0f, false, false);
	}

	this->DrawInfo();
	this->DrawScene();
}

/* The texts on the bottom screen. */
void TownViewer::DrawInfo() const {
	const int id = this->acres[this->row() * Size + this->column()];

	printTextCentered(Lang::get("TOWN_VIEWER"), 0, 2, false, true);
	printText(Lang::get("FIND_ACRE"), 160, 24, false, true);
	printText(std::to_string(this->column()) + " | " + std::to_string(this->row()), 160, 39, false, true);
	printTextMaxW(AcreInfo::name(id), 94, 1, 160, 54, false, true);
	printText(Lang::get("VIEWER_SEASON"), 160, 76, false, true);
	printText(std::to_string(TownDate::month(this->date)) + "/" + std::to_string(TownDate::day(this->date)), 160, 91, false, true);
	printText(Lang::get("VIEWER_CONTROLS"), 160, 110, false, true);
	this->DrawMarker(RED);
}

void TownViewer::DrawMarker(u8 color) const {
	drawOutline(MapX + (int)(this->x * MapAcre / 32) - MarkerSize / 2, MapY + (int)(this->y * MapAcre / 32) - MarkerSize / 2, MarkerSize, MarkerSize, color, false, true);
}

void TownViewer::DrawScene() const {
	const float distance = cameras[this->zoom].distance, pitch = cameras[this->zoom].pitch;
	const float up = sinf(pitch), back = cosf(pitch);
	const float eyeY = Radius + distance * up, eyeZ = distance * back;
	const float tanY = tanf(FieldOfView * (float)M_PI / 360), tanX = tanY * 256 / 192;

	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	gluPerspective(FieldOfView, 256.0f / 192.0f, Near, Far);
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();
	gluLookAt(0, eyeY, eyeZ, 0, Radius, 0, 0, 1, 0);

	/* Draw the acres the camera can see, the town is turned so that the middle of the screen is on top of the roll. */
	for (int i = 0; i < Size * Size; i++) {
		const float angle = ((i / Size) + 0.5f - this->y / 32) * RowAngle;
		const float acreX = (i % Size) * 32 + 16 - this->x, acreY = Radius * cosf(angle), acreZ = Radius * sinf(angle);

		/* Behind the horizon. */
		const float edge = std::max(0.0f, fabsf(angle) - RowAngle / 2);
		const float edgeZ = angle < 0 ? -sinf(edge) : sinf(edge);
		if (edge > (float)M_PI / 2 + 0.3f || eyeY * cosf(edge) + eyeZ * edgeZ < Radius - 8) continue;

		/* Next to the screen. An acre fits into a ball with a radius of 24. */
		const float toY = acreY - eyeY, toZ = acreZ - eyeZ;
		const float depth = -toY * up - toZ * back, high = toY * back - toZ * up;
		if (depth < -24 || fabsf(acreX) > std::max(0.0f, depth) * tanX + 30 || fabsf(high) > std::max(0.0f, depth) * tanY + 26) continue;

		const Mesh &acre = this->land.at(this->acres[i]);
		glPushMatrix();
		glTranslatef32(floattof32((i % Size) * 32 - this->x), 0, 0);
		glRotateXi((int)(((i / Size) - this->y / 32) * RowAngle * DEGREES_IN_CIRCLE / (2 * (float)M_PI)));
		glScalef32(acre.model.scale + acre.model.scale / 256, acre.model.scale, acre.model.scale); // A bit wider, so there is no gap to the next one.
		acre.draw();
		glPopMatrix(1);
	}

	/* Find the rows of tiles the camera can see, the closest ones are first. */
	struct VisibleRow {
		int index, angle, treeLean, buildingLean; // The angles are for glRotateXi.
		float width;
	} rows[TownObjects::Rows];
	int amount = 0;

	constexpr float AngleUnits = DEGREES_IN_CIRCLE / (2 * (float)M_PI);
	for (int row = TownObjects::Rows - 1; row >= 0; row--) {
		if (this->objects->row(row, false).empty() && this->objects->row(row, true).empty()) continue;

		const int angle = ((row + 0.5f) / 16 - this->y / 32) * (RowAngle * AngleUnits);
		if (abs(angle) > DEGREES_IN_CIRCLE / 4) continue;

		/* How far the camera is above the ground there and to the south of it. */
		const float rowY = f32tofloat(cosLerp(angle)), rowZ = f32tofloat(sinLerp(angle));
		const float above = eyeY * rowY + eyeZ * rowZ - Radius, south = eyeZ * rowY - eyeY * rowZ;
		if (above < -8) continue; // Behind the horizon.

		const float toY = Radius * rowY - eyeY, toZ = Radius * rowZ - eyeZ;
		const float depth = -toY * up - toZ * back, high = toY * back - toZ * up;
		if (depth < 0 || fabsf(high) > depth * tanY + 10) continue;

		const float seenFrom = above > south ? atan2f(above, south) : 0; // It doesn't matter if it's less than 45 degrees.
		const float treeLean = std::max(seenFrom - MaxTreeAngle, 0.0f), buildingLean = std::max(seenFrom - MaxBuildingAngle, 0.0f);
		rows[amount++] = { row, angle, (int)(-treeLean * AngleUnits), (int)(-buildingLean * AngleUnits), depth * tanX + 2 };
	}

	/* Draw everything that stands there. If it's too much for the 3D chip, only the small things that are far away are missing. */
	bool full = false;
	for (int i = 0; i < amount * 2 && !full; i++) {
		const VisibleRow &row = rows[i % amount];
		const std::vector<TownObjects::Object> &objects = this->objects->row(row.index, i >= amount);
		if (objects.empty()) continue;

		glPushMatrix();
		glRotateXi(row.angle);

		for (const TownObjects::Object &object : objects) {
			const float objectX = object.x - this->x;
			if (fabsf(objectX) > row.width + object.mesh->model.reach) continue;

			full = GFX_POLYGON_RAM_USAGE > MaxPolygons || GFX_VERTEX_RAM_USAGE > MaxPoints;
			if (full) break;

			glPushMatrix();
			glTranslatef32(floattof32(objectX), floattof32(Radius + object.ground), 0);
			if (object.shape == TownObjects::Object::Tree) glRotateXi(row.treeLean);
			else if (object.shape == TownObjects::Object::Building) glRotateXi(row.buildingLean);
			if (object.y != 0) glTranslatef32(0, floattof32(object.y), floattof32(object.z));
			glScalef32(object.mesh->model.scale, object.mesh->model.scale, object.mesh->model.scale);
			object.mesh->draw();
			glPopMatrix(1);
		}

		glPopMatrix(1);
	}

	glFlush(GL_WBUFFERING); // Flat items are very close to the ground.
}

void TownViewer::Logic(u16 hDown, touchPosition touch) {
	if (hDown & KEY_B) {
		Gui::screenBack();
		Gui::DrawScreen();
		Gui::showPointer(true);
		updateOam();
		return;
	}

	if (hDown & (KEY_X | KEY_Y)) {
		const int oldDate = this->date;
		this->date = (this->date + (hDown & KEY_X ? 1 : TownDate::Amount - 1)) % TownDate::Amount;
		redrawLayer(false, [this] { this->DrawInfo(); });

		if (!this->loadDate(this->date)) {
			this->date = oldDate;
			redrawLayer(false, [this] { this->DrawInfo(); });
		}
		return;
	}

	const u32 held = keysHeld();
	float newX = this->x, newY = this->y;
	int newZoom = this->zoom;

	const float speed = cameras[this->zoom].speed;
	if (held & KEY_LEFT) newX -= speed;
	if (held & KEY_RIGHT) newX += speed;
	if (held & KEY_UP) newY -= speed;
	if (held & KEY_DOWN) newY += speed;
	if ((hDown & KEY_L) && newZoom < Zooms - 1) newZoom++;
	if ((hDown & KEY_R) && newZoom > 0) newZoom--;

	if ((held & KEY_TOUCH) && touch.px >= MapX && touch.px < MapX + MapSize && touch.py >= MapY && touch.py < MapY + MapSize) {
		newX = (touch.px - MapX) * 32.0f / MapAcre;
		newY = (touch.py - MapY) * 32.0f / MapAcre;
	}

	const float side = cameras[newZoom].side;
	newX = std::min(std::max(newX, side), Size * 32 - side);
	newY = std::min(std::max(newY, 40.0f), cameras[newZoom].south);
	if (newX == this->x && newY == this->y && newZoom == this->zoom) return;

	const int oldAcre = this->row() * Size + this->column();
	this->DrawMarker(CLEAR);
	this->x = newX;
	this->y = newY;
	this->zoom = newZoom;
	this->DrawMarker(RED);

	this->DrawScene();
	if (this->row() * Size + this->column() != oldAcre) redrawLayer(false, [this] { this->DrawInfo(); });
}
