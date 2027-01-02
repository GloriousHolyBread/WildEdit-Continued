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

#include "coreUtils.hpp"
#include "townObjects.hpp"

#include <algorithm>
#include <cstdio>
#include <ctime>

/* The first day of each look of the town. The ground is one of 12 texture sets, the weeds and the cracks of buried items have palettes with numbers. */
static constexpr struct { u8 month, day; char ground; u8 weeds, cracks; } dates[TownDate::Amount] = {
	{ 12, 11, 'j', 9, 3 }, { 2, 4, 'k', 9, 2 }, { 2, 18, 'l', 9, 1 }, { 2, 25, 'a', 0, 0 }, { 4, 1, 'b', 1, 0 }, { 4, 4, 'b', 1, 0 },
	{ 4, 9, 'b', 1, 0 }, { 7, 23, 'c', 2, 0 }, { 9, 16, 'd', 3, 0 }, { 10, 1, 'e', 4, 0 }, { 10, 5, 'e', 4, 0 }, { 10, 11, 'e', 4, 0 },
	{ 10, 17, 'f', 5, 0 }, { 10, 21, 'f', 5, 0 }, { 10, 26, 'f', 5, 0 }, { 10, 31, 'g', 6, 0 }, { 11, 3, 'g', 6, 0 }, { 11, 10, 'g', 6, 0 },
	{ 11, 14, 'h', 7, 1 }, { 11, 20, 'h', 7, 1 }, { 11, 26, 'i', 8, 2 }, { 12, 2, 'i', 8, 2 }
};

/* There is snow on the first 3. Half of the normal trees bloom from April 1, all of them from April 4. */
static constexpr int SnowDates = 3, FirstBloom = 4, SecondBloom = 5;

int TownDate::month(int date) { return dates[date].month; }
int TownDate::day(int date) { return dates[date].day; }
char TownDate::ground(int date) { return dates[date].ground; }
bool TownDate::snow(int date) { return date < SnowDates; }

int TownDate::today() {
	const time_t now = time(nullptr) - 6 * 60 * 60; // A day starts at 6 in the game.
	const tm *today = localtime(&now);
	if (!today) return 0;

	/* The first one goes on until the next year. */
	const int day = (today->tm_mon + 1) * 100 + today->tm_mday;
	if (day >= dates[0].month * 100 + dates[0].day) return 0;

	int date = 0;
	while (date + 1 < Amount && day >= dates[date + 1].month * 100 + dates[date + 1].day) date++;
	return date;
}

/* Which picture is used for the items on the ground, from the ID up to the next one. */
static constexpr struct { u16 id; const char *icon; } itemIcons[] = {
	{ 0x1000, "paperbag" }, { 0x1100, "box" }, { 0x1188, "leaf" }, { 0x11A8, "cloth" }, { 0x12A8, "leaf" }, { 0x12B0, "cage" },
	{ 0x12E8, "leaf" }, { 0x1320, "dust" }, { 0x1323, "box" }, { 0x1369, "toolbox" }, { 0x136A, "gtoolbox" }, { 0x136B, "toolbox" },
	{ 0x1373, "gtoolbox" }, { 0x1374, "toolbox" }, { 0x1375, "gtoolbox" }, { 0x1376, "toolbox" }, { 0x1377, "gtoolbox" },
	{ 0x1378, "toolbox" }, { 0x1379, "gtoolbox" }, { 0x137A, "toolbox" }, { 0x137B, "gtoolbox" }, { 0x137C, "leaf" },
	{ 0x137D, "paperbag" }, { 0x1380, "box" }, { 0x1408, "tane" }, { 0x1429, "box" }, { 0x1471, "tane" }, { 0x1492, "moneybag" },
	{ 0x14FE, "paperbag" }, { 0x1518, "apple" }, { 0x1519, "orange" }, { 0x151A, "pear" }, { 0x151B, "peach" }, { 0x151C, "cherry" },
	{ 0x151D, "paperbag" }, { 0x151F, "bottle_mail" }, { 0x1521, "leaf" }, { 0x1531, "kabu" }, { 0x153B, "r_kabu" }, { 0x1542, "acorn" },
	{ 0x1547, "leaf" }, { 0x1548, "coconut" }, { 0x1549, "fossil" }, { 0x154A, "kabu" }, { 0x1554, "makigai2" }, { 0x1555, "makigai" },
	{ 0x1556, "makigai2" }, { 0x1557, "sango" }, { 0x1558, "makigai" }, { 0x1559, "makigai2" }, { 0x155A, "makigai" }, { 0x155B, "makigai2" },
	{ 0x155D, "leaf" }, { 0x155E, "paperbag" }, { 0x155F, "box" }, { 0x1563, "leaf" }, { 0x1564, "toolbox" }, { 0x1565, "deliver_l" },
	{ 0x1566, "seedpitfall" }, { 0x1567, "paperbag" }, { 0x1568, "gear" }, { 0x1569, "honeycomb" }, { 0x156A, "clover" },
	{ 0x156B, "present" }, { 0x156C, "toolbox" }, { 0x156D, "seedpitfall" }, { 0x156E, "leaf" }, // Furniture.
	{ 0x45DC, "haniwa" }, { 0x47D8, "leaf" }
};

/* Which of the 20 houses each villager has. */
static constexpr u8 villagerHouses[] = {
	0, 1, 2, 17, 2, 3, 4, 5, 6, 7, 8, 14, 6, 9, 10, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 0, 14, 17, 4, 5, 6, 7, 9, 3, 1, 2, 3, 8,
	3, 9, 6, 10, 11, 12, 13, 14, 15, 16, 6, 17, 18, 19, 0, 1, 2, 3, 3, 17, 14, 4, 5, 6, 7, 12, 9, 8, 10, 11, 12, 13, 14, 8, 15, 16, 17,
	10, 13, 18, 19, 0, 1, 2, 5, 5, 6, 8, 3, 4, 7, 3, 8, 9, 10, 11, 18, 19, 12, 13, 14, 15, 16, 17, 5, 18, 19, 0, 1, 2, 2, 3, 4, 5, 0,
	2, 6, 7, 8, 9, 10, 11, 12, 13, 5, 19, 14, 11, 15, 17, 17, 18, 19, 0, 1, 2, 3, 4, 4, 5, 4, 5, 6, 7, 7, 15, 6, 2, 11, 3, 19, 13
};

/* Write a text like printf does. */
template <typename... Args>
static std::string format(const char *text, Args... args) {
	char buffer[64];
	snprintf(buffer, sizeof(buffer), text, args...);
	return buffer;
}

struct TownObjects::Loader {
	GameRom &rom;
	TextureMemory &memory;
	const Sav &save;
	std::map<std::string, Mesh> &meshes;
	int date;

	std::map<std::string, std::vector<u8>> files;
	std::map<std::string, NitroTextures> sets;

	/* The letter of the files for the season. */
	char season() const { return TownDate::snow(this->date) ? 'w' : 's'; }

	const std::vector<u8> &file(const std::string &path) {
		const auto known = this->files.find(path);
		if (known != this->files.end()) return known->second;

		std::vector<u8> data = this->rom.read(path);

		/* The buildings are in archives, they only have 1 model. */
		for (std::vector<u8> &packed : GameRom::unpack(data)) {
			if (packed.size() > 4 && std::equal(packed.begin(), packed.begin() + 4, "BMD0")) {
				data = std::move(packed);
				break;
			}
		}

		return this->files[path] = std::move(data);
	}

	const NitroTextures &set(const std::string &path) {
		const auto known = this->sets.find(path);
		if (known != this->sets.end()) return known->second;

		NitroTextures &set = this->sets[path];
		set.load(this->file(path));
		return set;
	}

	/* A byte of the save, only for the regions where it's known. */
	u8 saved(u32 offset) const {
		const WWRegion region = this->save.getRegion();
		return region == WWRegion::EUR || region == WWRegion::USA ? this->save.savePointer()[offset] : 0;
	}
};

/* Load a model with its textures, or return the one that's already there. It's nullptr if that failed. */
const Mesh *TownObjects::load(Loader &loader, const Source &source) {
	const std::string key = source.model + source.name + source.palettes + source.palette + std::to_string(source.color);
	const auto known = loader.meshes.find(key);
	if (known != loader.meshes.end()) return known->second.model.parts.empty() ? nullptr : &known->second;

	Mesh &mesh = loader.meshes[key];
	if (!mesh.model.loadPosed(loader.file(source.model), source.name)) {
		mesh.model.parts.clear();
		return nullptr;
	}

	std::vector<const NitroTextures *> sets;
	for (const std::string &path : source.textures) sets.push_back(&loader.set(path));
	if (sets.empty()) sets.push_back(&loader.set(source.model));
	const NitroTextures *colors = source.palettes.empty() ? nullptr : &loader.set(source.palettes);

	std::vector<NitroModel::Part> parts;
	for (NitroModel::Part &part : mesh.model.parts) {
		for (const NitroTextures *set : sets) {
			u32 texture, palette;
			if (!loader.memory.addTexture(*set, part.texture, texture)) continue;

			/* The palettes for the seasons are called "tree_leaf03_pl" instead of "tree_leaf_pl". */
			const NitroTextures &from = colors ? *colors : *set;
			const std::string start = part.palette.substr(0, part.palette.size() - std::min<size_t>(part.palette.size(), 3));

			if ((!source.palette.empty() && loader.memory.addPalette(from, source.palette, texture, palette)) ||
				(source.color != -1 && loader.memory.addPalette(from, start + format("%02d_pl", source.color), texture, palette)) ||
				loader.memory.addPalette(from, part.palette, texture, palette)) {

				mesh.textures.push_back(texture | part.textureFlags);
				mesh.palettes.push_back(palette);
				parts.push_back(std::move(part));
			}
			break;
		}
	}

	/* Parts without a texture are only there at night, like the light of the windows. */
	mesh.model.parts = std::move(parts);
	return mesh.model.parts.empty() ? nullptr : &mesh;
}

/* How high the ground is, only the beach isn't flat. */
static float groundHeight(u8 type) {
	switch(type) {
		case 0x53: return -0.26f;

		case 0x54:
		case 0x55: return -0.5f;

		case 0x17: return -0.8f;

		case 0x08: // Sea and river.
		case 0x0B ... 0x12:
		case 0x56:
		case 0x57: return -1;
	}

	return 0;
}

void TownObjects::load(GameRom &rom, TextureMemory &memory, const Sav &save, const std::array<std::vector<u8>, 36> &ground, int date) {
	this->meshes.clear();
	for (int i = 0; i < Rows; i++) {
		this->rows[i].clear();
		this->smallRows[i].clear();
	}

	const std::unique_ptr<Town> town = save.town();
	Loader loader = { rom, memory, save, this->meshes, date, { }, { } };

	/* The buildings are first, if there isn't enough memory for everything. */
	for (const bool buildings : { true, false }) {
		for (int i = 0; i < 4096; i++) {
			const u16 id = town->item(i)->id();
			if ((id >= 0x5000 && id < 0x6000) != buildings) continue;

			/* The items are only on the 4x4 acres in the middle. */
			const int acre = (i / 1024 + 1) * 6 + (i / 256) % 4 + 1, tile = i % 256;
			const int column = (acre % 6) * 16 + tile % 16, row = (acre / 6) * 16 + tile / 16;

			if (buildings) {
				this->addBuilding(loader, id, column, row);
			} else {
				const std::vector<u8> &types = ground[acre];
				this->add(loader, id, town->itemBuried(i), column, row, (size_t)tile < types.size() ? groundHeight(types[tile]) : 0);
			}
		}
	}
}

void TownObjects::add(Loader &loader, u16 id, bool buried, int column, int row, float height) {
	if (id >= 0x5000) return; // Nothing or a part of something bigger.

	const char season = loader.season();
	Source source;

	if (buried || id == 0xA6 || id == 0xFE) {
		source = { "/fg/hole/obj_crack.nsbmd", "", { }, "/fg/hole/obj_crack_pl.nsbtx", format("obj_crack%d_pl", dates[loader.date].cracks) };

	} else if (id == 0xFC || id == 0xFD) {
		source = { "/fg/hole/obj_hole.nsbmd", "", { }, "/fg/hole/obj_hole_pl.nsbtx", format("obj_hole%d_pl", dates[loader.date].cracks) };

	} else if (id >= 0x1000) {
		const auto icon = std::upper_bound(std::begin(itemIcons), std::end(itemIcons), id, [](u16 id, const auto &entry) { return id < entry.id; });
		source = { "/fg/icon/icon.nsbmd", (icon - 1)->icon };

	} else if (id <= 0x1C || (id >= 0x6E && id <= 0xA5)) {
		/* They have the same order 3 times: normal, parched and watered. */
		const bool dry = id >= 0x6E;
		const int flower = dry ? (id - 0x6E) % 28 : id;
		static constexpr struct { int first; const char *name; } flowers[] = { { 0, "tulip" }, { 6, "pansy" }, { 12, "cosmos" }, { 18, "rose" }, { 26, "suzuran" }, { 27, "rafflesia" } };

		int kind = 5;
		while (flower < flowers[kind].first) kind--;
		int color = flower - flowers[kind].first;
		if (flower == 0x1C) { // Gold roses.
			kind = 3;
			color = 8;
		}

		const std::string name = flowers[kind].name, path = "/fg/flower/" + name + "/" + name;
		source = { path + ".nsbmd", "", { path + ".nsbtx" }, path + "_palette.nsbtx" };
		source.palette = (dry && kind < 4 ? "a_" : "") + name + (dry ? "_s00_pl" : format("%02d_pl", color));

	} else if (id == 0x1D || id == 0x1E) {
		source = { "/fg/flower/tanpopo.nsbmd", id == 0x1D ? "tanpopo" : "tanpopo_w" };

	} else if (id <= 0x24) {
		source = { id <= 0x20 ? "/fg/grass/clover.nsbmd" : format("/fg/grass/grass%c.nsbmd", 'A' + id - 0x21), "", { }, "/fg/grass/grass_palette.nsbtx" };
		source.palette = format("grass%02d_pl", dates[loader.date].weeds);

	} else if (id >= 0xA7 && id <= 0xC6) {
		/* A pattern of a player, it's not in the game. */
		const int index = id - 0xA7;
		const std::string name = format("pattern%d", index);

		if (!loader.sets.count(name)) {
			NitroTextures &set = loader.sets[name];
			const std::unique_ptr<Player> player = loader.save.player(index / 8);
			const std::unique_ptr<Pattern> pattern = player ? player->pattern(index % 8) : nullptr;
			if (!pattern) return;

			std::unique_ptr<PatternImage> picture = pattern->image();
			const Image image = CoreUtils::patternimage(picture, 0);
			if (image.bitmap.size() != 1024) return;

			for (size_t i = 0; i < image.bitmap.size(); i += 2) set.textures.push_back(image.bitmap[i] | image.bitmap[i + 1] << 4);
			for (const u16 color : image.palette) {
				set.palettes.push_back(color);
				set.palettes.push_back(color >> 8);
			}
			set.textureFormats["myD"] = GL_RGB16 << 26 | TEXTURE_SIZE_32 << 20 | TEXTURE_SIZE_32 << 23;
			set.paletteOffsets[name] = 0;
		}

		source = { "/fg/obj_myD.nsbmd", "", { name }, name, name };

	} else if (id >= 0xD4 && id <= 0xE2) {
		source = { id == 0xE2 ? "/fg/grass/redTurnip_s.nsbmd" : "/fg/grass/redTurnip.nsbmd" };

	} else if (id >= 0xE3 && id <= 0xFB) {
		source = { format("/fg/stone/obj_stn%c.nsbmd", season), format("obj_stn%c%c", 'A' + (id - 0xE3) % 5, season) };

	} else return this->addTree(loader, id, column, row, height);

	if (const Mesh *mesh = load(loader, source)) this->smallRows[row].push_back({ mesh, column * 2 + 1.0f, height });
}

void TownObjects::addTree(Loader &loader, u16 id, int column, int row, float height) {
	enum Kind { Normal, Cedar, Palm } kind = Normal;
	static constexpr const char *names[] = { "tree", "cedar", "palm" };
	constexpr int Dead = -1, Full = 4;

	const float x = column * 2 + 1.0f;
	int variety = (column + row) & 1; // There are 2 kinds of normal trees, they bloom and change their color on different days. Fruit trees are the 3rd one.
	int stage, stump = 0;
	const char *fruit = nullptr;

	if (id == 0x25) stage = Dead;
	else if (id >= 0x26 && id <= 0x2A) stage = id - 0x26;
	else if (id >= 0x2B && id <= 0x2E) stump = id - 0x2A;
	else if (id >= 0x2F && id <= 0x56) {
		static constexpr const char *fruits[] = { "peach", "apple", "orange", "pear", "cherry" };
		stage = std::min((id - 0x2F) % 8, Full);
		if ((id - 0x2F) % 8 == Full) fruit = fruits[(id - 0x2F) / 8];
		variety = 2;

	} else if (id >= 0x57 && id <= 0x5B) {
		stage = id - 0x57;
		if (stage == Full) fruit = "moneybag";

	} else if (id >= 0x5C && id <= 0x61) {
		kind = Cedar;
		stage = id - 0x5D;

	} else if (id >= 0x62 && id <= 0x65) {
		kind = Cedar;
		stump = id - 0x61;

	} else if (id >= 0x66 && id <= 0x69) {
		stage = Full;
		if (id == 0x69) {
			fruit = "acorn";
			variety = 2;
		}

	} else if (id >= 0x6A && id <= 0x6D) {
		kind = Cedar;
		stage = Full;

	} else if (id >= 0xC7 && id <= 0xCF) {
		kind = Palm;
		stage = std::min(id - 0xC8, Full);
		if (id == 0xCC) fruit = "coconut";

	} else if (id >= 0xD0 && id <= 0xD3) {
		kind = Palm;
		stump = id - 0xCF;

	} else if (id >= 0xFF && id <= 0x102) {
		stump = id - 0xFE;

	} else return;

	const auto place = [&](const Source &source, float moveX, float moveY, float moveZ) {
		if (const Mesh *mesh = load(loader, source)) this->rows[row].push_back({ mesh, x + moveX, height, moveY, moveZ, stump == 0 ? Object::Tree : Object::Flat });
	};

	if (stump) return place({ "/fg/tree/stamp/stamp.nsbmd", format("%s%02d_stamp", names[kind], stump) }, 0, 0, 0);

	/* Blooming trees have their own leaves. */
	char season = loader.season();
	if (kind == Normal && ((variety == 0 && loader.date == FirstBloom) || (variety < 2 && loader.date == SecondBloom))) season = 'f';

	const std::string folder = std::string("/fg/tree/") + names[kind];
	const std::string file = std::string("/") + names[kind] + (stage == Dead ? "_dead" : stage == 0 ? "_baby" : format("_%02d", stage)) + season;
	const char *baby = stage <= 0 ? "_baby" : "";

	Source source = { folder + "_mdl" + file + ".nsbmd", "", { folder + "_tex" + file + ".nsbtx" } };
	source.palettes = kind == Normal ? format("/fg/tree/tree_pal/tree%s_set%c.nsbtx", baby, 'A' + variety) : format("/fg/tree/cedar_pal/cedar%s_set.nsbtx", baby);
	source.color = (loader.date + 19) % 22; // The palettes start after the snow.
	place(source, 0, 0, 0);

	if (fruit) {
		static constexpr float places[][3] = { { -1.0625f, 2.5f, -0.0625f }, { 1.0625f, 3, -0.5f }, { -0.1875f, 3.875f, -0.9375f } };
		static constexpr float palmPlaces[][3] = { { -0.4375f, 2.3875f, -0.1125f }, { 0.28125f, 2.0437f, -0.03125f } };

		for (int i = 0; i < (kind == Palm ? 2 : 3); i++) {
			const float (&move)[3] = kind == Palm ? palmPlaces[i] : places[i];
			place({ "/fg/icon/icon.nsbmd", fruit }, move[0], move[1], move[2]);
		}
	}

	/* Festive lights. */
	if (id == 0x6D) {
		place({ "/fg/tree/cedar_mdl/obj_x_cedar.nsbmd", "", { "/fg/tree/cedar_tex/obj_x_cedar.nsbtx" }, "/fg/tree/cedar_pal/obj_x_cedar_pl.nsbtx", format("o_x_cedar%d_pl", (column + row) % 3) }, 0, 0, 0);
	}
}

void TownObjects::addBuilding(Loader &loader, u16 id, int column, int row) {
	const int building = id - 0x5000;
	if (building > 0x21 || building == 0x1D) return; // The mailbox belongs to the house.

	const char season = loader.season();
	Source source;

	if (building >= 1 && building <= 8) {
		const std::unique_ptr<Villager> villager = loader.save.villager(building - 1);
		if (!villager || !villager->exist()) return;

		/* The villager decides the shape, the town the 4 kinds of walls and roofs. */
		const int shape = villagerHouses[villager->id() % sizeof(villagerHouses)], design = loader.saved(0x1592C + shape % 4) % 25;
		const std::string path = format("/str/npcHs/%d/obj_house%d_%d%c", shape / 4, shape / 4, shape % 4, season);
		const char letter = 'A' + design / 5;
		source = { path + ".arc", "", { path + ".nsbtx", format("/str/npcHsTex/%c/house_%c%d%c.nsbtx", letter, letter, design % 5, season) } };

	} else if (building == 0x0B) {
		const std::string path = format("/str/chkp/obj_check%d%c", loader.saved(0x15B58) % 3, season);
		source = { path + ".arc", "", { path + ".nsbtx" } };

	} else {
		/* Some only exist in the winter. */
		std::string path = format("/str/arc/%d/str%d%c", building, building, season);
		if (loader.file(path + ".arc").empty()) path.back() = 'w';
		source = { path + ".arc", "", { path + ".nsbtx" } };

		/* The color of the roof. */
		if (building >= 0x14 && building <= 0x1A) {
			source.textures.push_back(format("/str/plHsTex/home%X%c.nsbtx", ((loader.saved(0xFAF8) | loader.saved(0xFAF9) << 8) >> 6) & 0xF, season));
		}
	}

	source.palettes = format("/str/house_pl/house_pl_%c.nsbtx", season);
	if (const Mesh *mesh = load(loader, source)) this->rows[row].push_back({ mesh, column * 2 + 1.0f, 0, 0, 0, Object::Building });
}
