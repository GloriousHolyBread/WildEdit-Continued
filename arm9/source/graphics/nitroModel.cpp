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

#include "nitroModel.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <initializer_list>

namespace {
	/* A part of a file. Reading outside of it returns 0. */
	struct Data {
		const u8 *start = nullptr;
		u32 size = 0;

		u8 byte(u32 offset) const { return offset < this->size ? this->start[offset] : 0; }
		u16 half(u32 offset) const { return this->byte(offset) | this->byte(offset + 1) << 8; }
		u32 word(u32 offset) const { return this->half(offset) | (u32)this->half(offset + 2) << 16; }
		bool has(u32 offset, u32 length) const { return offset <= this->size && length <= this->size - offset; }

		Data from(u32 offset) const {
			if (offset >= this->size) return { };
			return { this->start + offset, this->size - offset };
		}

		std::vector<u8> copy(u32 offset, u32 length) const {
			if (!this->has(offset, length)) return { };
			return std::vector<u8>(this->start + offset, this->start + offset + length);
		}
	};

	/* A list with names, the values have the offset in the file. */
	struct Entry {
		std::string name;
		u32 offset;
	};

	std::vector<Entry> readList(const Data &data, u32 offset) {
		std::vector<Entry> entries;
		const u32 amount = data.byte(offset + 1), values = offset + data.half(offset + 6);
		const u32 valueSize = data.half(values), names = values + data.half(values + 2);

		for (u32 i = 0; i < amount; i++) {
			if (!data.has(names + i * 16, 16)) return { };

			char name[17] = { 0 };
			memcpy(name, data.start + names + i * 16, 16);
			entries.push_back({ name, values + 4 + i * valueSize });
		}

		return entries;
	}

	/* Get a section of a file by its 4 letters. */
	Data findSection(const std::vector<u8> &file, const char *name) {
		const Data data = { file.data(), (u32)file.size() };

		for (u32 i = 0; i < data.half(14); i++) {
			const Data section = data.from(data.word(16 + i * 4));
			if (section.size > 8 && memcmp(section.start, name, 4) == 0) return section;
		}

		return { };
	}

	/* How many bytes follow after each render command, -1 if it's not known. u8 next is the 2nd byte after the command. */
	int renderLength(u8 command, u8 next) {
		const int extra = ((command >> 5) & 1) + ((command >> 6) & 1);

		switch(command & 0x1F) {
			case 0x00: // Nothing.
			case 0x0B: // Scale.
				return 0;

			case 0x03: // Get matrix.
			case 0x04: // Material.
			case 0x05: // Shape.
				return 1;

			case 0x02: // Visible.
			case 0x0C: // Reflections.
			case 0x0D:
				return 2;

			case 0x06: // Node.
				return 3 + extra;

			case 0x07: // Look to the camera.
			case 0x08:
				return 1 + extra;

			case 0x09: // Mix matrices.
				return 2 + next * 3;
		}

		return -1;
	}

	/* The materials have the flags, the names of the textures and palettes are in 2 other lists. */
	std::vector<NitroModel::Part> readMaterials(const Data &materials) {
		const std::vector<Entry> list = readList(materials, 4);
		std::vector<NitroModel::Part> looks(list.size());

		for (size_t i = 0; i < list.size(); i++) {
			const Data material = materials.from(materials.word(list[i].offset));
			looks[i].diffuseAmbient = material.word(0x04);
			looks[i].polyFormat = material.word(0x0C) & material.word(0x10);
			looks[i].textureFlags = material.word(0x14) & 0xC00F0000;
		}

		for (int type = 0; type < 2; type++) {
			for (const Entry &entry : readList(materials, materials.half(type * 2))) {
				for (int i = 0; i < materials.byte(entry.offset + 2); i++) {
					const u8 index = materials.byte(materials.half(entry.offset) + i);
					if (index < looks.size()) (type == 0 ? looks[index].texture : looks[index].palette) = entry.name;
				}
			}
		}

		return looks;
	}

	/* Where a part of a model is. The first 3 rows turn and resize it, the last one moves it. */
	struct Matrix {
		float rows[4][3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 }, { 0, 0, 0 } };

		/* Do this one first and then the other one. */
		Matrix then(const Matrix &other) const {
			Matrix result;
			for (int row = 0; row < 4; row++) {
				for (int column = 0; column < 3; column++) {
					result.rows[row][column] = row == 3 ? other.rows[3][column] : 0;
					for (int i = 0; i < 3; i++) result.rows[row][column] += this->rows[row][i] * other.rows[i][column];
				}
			}

			return result;
		}

		static Matrix resize(float x, float y, float z) {
			Matrix result;
			result.rows[0][0] = x;
			result.rows[1][1] = y;
			result.rows[2][2] = z;
			return result;
		}
	};

	float fixed(u32 value) { return (s32)value / 4096.0f; }
	float fixed16(u16 value) { return (s16)value / 4096.0f; }

	/* Read where a node is compared to its parent. Everything that isn't moved, turned or resized is left out of the file. */
	Matrix readNode(const Data &node) {
		const u16 flags = node.half(0);
		Matrix turn, move;
		u32 pos = 4;

		if (!(flags & 1)) {
			for (int i = 0; i < 3; i++) move.rows[3][i] = fixed(node.word(pos + i * 4));
			pos += 12;
		}

		if (!(flags & 2)) {
			if (flags & 8) { // Only turned in one direction, that's stored with 2 values.
				static constexpr u8 others[9][4] = { { 4, 5, 7, 8 }, { 3, 5, 6, 8 }, { 3, 4, 6, 7 }, { 1, 2, 7, 8 }, { 0, 2, 6, 8 }, { 0, 1, 6, 7 }, { 1, 2, 4, 5 }, { 0, 2, 3, 5 }, { 0, 1, 3, 4 } };
				const u8 middle = std::min((flags >> 4) & 0xF, 8);
				const float a = fixed16(node.half(pos)), b = fixed16(node.half(pos + 2));
				float *values = &turn.rows[0][0];

				std::fill(values, values + 9, 0.0f);
				values[middle] = flags & 0x100 ? -1 : 1;
				values[others[middle][0]] = a;
				values[others[middle][1]] = b;
				values[others[middle][2]] = flags & 0x200 ? -b : b;
				values[others[middle][3]] = flags & 0x400 ? -a : a;
				pos += 4;

			} else {
				turn.rows[0][0] = fixed16(node.half(2));
				for (int i = 1; i < 9; i++) turn.rows[i / 3][i % 3] = fixed16(node.half(pos + (i - 1) * 2));
				pos += 16;
			}
		}

		if (!(flags & 4)) turn = Matrix::resize(fixed(node.word(pos)), fixed(node.word(pos + 4)), fixed(node.word(pos + 8))).then(turn);
		return turn.then(move);
	}

	/* Commands of the 3D chip, 4 of them are in front of their values. */
	class CommandList {
	public:
		std::vector<u32> words = { 0 }; // The amount for glCallList.

		void add(u8 command, std::initializer_list<u32> values) {
			if (this->used == 4) {
				this->used = 0;
				this->header = this->words.size();
				this->words.push_back(0);
			}

			this->words[this->header] |= (u32)command << (this->used++ * 8);
			this->words.insert(this->words.end(), values);
			this->words[0] = this->words.size() - 1;
		}
	private:
		size_t header = 0;
		int used = 4;
	};

	/* How many values a command of the 3D chip has, -1 if models don't use it. */
	int commandLength(u8 command) {
		switch(command) {
			case 0x00: // Nothing.
			case 0x41: // End.
				return 0;

			case 0x14: // Get matrix.
			case 0x20: // Color.
			case 0x21: // Normal.
			case 0x22: // Position on the texture.
			case 0x24: // The different sizes of points.
			case 0x25:
			case 0x26:
			case 0x27:
			case 0x28:
			case 0x40: // Begin.
				return 1;

			case 0x23:
				return 2;

			case 0x1B: // Scale.
				return 3;
		}

		return -1;
	}

	/* The points of posed models are stored as half of their size, so they can be up to 16 units away. */
	constexpr float PosedScale = 2;

	/* Move all the points of a shape to where they belong. */
	bool poseShape(const Data &shape, Matrix matrix, const Matrix (&saved)[32], CommandList &out, float &reach) {
		float x = 0, y = 0, z = 0;
		const auto part = [](u32 value, int shift) { return (s32)(value << (22 - shift)) >> 22; }; // 10 bits.

		out.add(0x20, { 0x7FFF }); // Parts with light instead of colors are always fully bright.
		for (u32 pos = 0; pos < shape.size;) {
			const u32 commands = shape.word(pos);
			pos += 4;

			for (int i = 0; i < 4; i++) {
				const u8 command = commands >> (i * 8);
				const int length = commandLength(command);
				if (length == -1 || !shape.has(pos, length * 4)) return false;

				const u32 first = shape.word(pos), second = shape.word(pos + 4);
				bool point = true;

				switch(command) {
					case 0x23: // 3 * 16 bits.
						x = fixed16(first);
						y = fixed16(first >> 16);
						z = fixed16(second);
						break;

					case 0x24: // 3 * 10 bits.
						x = part(first, 0) / 64.0f;
						y = part(first, 10) / 64.0f;
						z = part(first, 20) / 64.0f;
						break;

					case 0x25: // Only 2 of them change.
						x = fixed16(first);
						y = fixed16(first >> 16);
						break;

					case 0x26:
						x = fixed16(first);
						z = fixed16(first >> 16);
						break;

					case 0x27:
						y = fixed16(first);
						z = fixed16(first >> 16);
						break;

					case 0x28: // The difference to the last one.
						x += part(first, 0) / 4096.0f;
						y += part(first, 10) / 4096.0f;
						z += part(first, 20) / 4096.0f;
						break;

					default:
						point = false;
				}

				if (point) {
					const float from[3] = { x, y, z };
					u32 to[3];

					for (int axis = 0; axis < 3; axis++) {
						float value = matrix.rows[3][axis];
						for (int j = 0; j < 3; j++) value += from[j] * matrix.rows[j][axis];
						if (!(fabsf(value) < 8 * PosedScale - 0.01f)) return false;

						reach = std::max(reach, fabsf(value));
						to[axis] = (u16)(s16)lroundf(value * 4096 / PosedScale);
					}
					out.add(0x23, { to[0] | to[1] << 16, to[2] });

				} else if (command == 0x14) {
					matrix = saved[first & 31];

				} else if (command == 0x1B) {
					matrix = Matrix::resize(fixed(first), fixed(second), fixed(shape.word(pos + 8))).then(matrix);

				} else if (command == 0x20 || command == 0x22 || command == 0x40) {
					out.add(command, { first });
				}

				pos += length * 4;
			}
		}

		return true;
	}
}

bool NitroModel::load(const std::vector<u8> &file) {
	this->parts.clear();

	const Data models = findSection(file, "MDL0");
	const std::vector<Entry> list = readList(models, 8);
	if (list.empty()) return false;

	const Data model = models.from(models.word(list[0].offset));
	const Data render = model.from(model.word(4)), materials = model.from(model.word(8)), shapes = model.from(model.word(12));
	this->scale = model.word(0x1C);

	const std::vector<Part> looks = readMaterials(materials);
	const std::vector<Entry> shapeList = readList(shapes, 0);

	/* Which shape uses which material. */
	u32 material = 0;
	for (u32 pos = 0; pos < render.size && (render.byte(pos) & 0x1F) != 0x01;) {
		const u8 command = render.byte(pos);
		const int length = renderLength(command, render.byte(pos + 2));
		if (length == -1) return false;

		if ((command & 0x1F) == 0x04) material = render.byte(pos + 1);
		if ((command & 0x1F) == 0x05) {
			const u32 index = render.byte(pos + 1);
			if (index >= shapeList.size() || material >= looks.size()) return false;

			const Data shape = shapes.from(shapes.word(shapeList[index].offset));
			const u32 start = shape.word(8), size = shape.word(12);
			if (size == 0 || (size & 3) || !shape.has(start, size)) return false;

			Part part = looks[material];
			part.commands.resize(1 + size / 4);
			part.commands[0] = size / 4;
			memcpy(&part.commands[1], shape.start + start, size);
			this->parts.push_back(std::move(part));
		}

		pos += 1 + length;
	}

	return !this->parts.empty();
}

bool NitroModel::loadPosed(const std::vector<u8> &file, const std::string &name) {
	this->parts.clear();
	this->reach = 0;
	this->scale = floattof32(PosedScale);

	const Data models = findSection(file, "MDL0");
	Data model;
	for (const Entry &entry : readList(models, 8)) {
		if (!model.size && (name.empty() || name == entry.name)) model = models.from(models.word(entry.offset));
	}
	if (!model.size) return false;

	const Data render = model.from(model.word(4)), nodes = model.from(0x40), shapes = model.from(model.word(12));
	const std::vector<Part> looks = readMaterials(model.from(model.word(8)));
	const std::vector<Entry> nodeList = readList(nodes, 0), shapeList = readList(shapes, 0);
	const float size = fixed(model.word(0x1C));

	Matrix matrix, saved[32];
	u32 material = 0;
	bool visible = true;

	for (u32 pos = 0; pos < render.size && (render.byte(pos) & 0x1F) != 0x01;) {
		const u8 command = render.byte(pos), first = render.byte(pos + 1);
		const int length = renderLength(command, render.byte(pos + 2));
		if (length == -1) return false;

		switch(command & 0x1F) {
			case 0x02:
				visible = render.byte(pos + 2) & 1;
				break;

			case 0x03:
				matrix = saved[first & 31];
				break;

			case 0x04:
				material = first;
				break;

			case 0x05: {
				if (first >= shapeList.size() || material >= looks.size()) return false;
				if (!visible) break;

				const Data shape = shapes.from(shapes.word(shapeList[first].offset));
				const u32 start = shape.word(8), bytes = shape.word(12);
				if (bytes == 0 || (bytes & 3) || !shape.has(start, bytes)) return false;

				CommandList commands;
				if (!poseShape({ shape.start + start, bytes }, matrix, saved, commands, this->reach)) return false;

				Part part = looks[material];
				part.polyFormat &= ~0xF; // Without lights.
				part.commands = std::move(commands.words);
				this->parts.push_back(std::move(part));
				break;
			}

			case 0x06: {
				if (first >= nodeList.size()) return false;

				/* The last bytes are where the matrix gets saved and which one to start with. */
				if (command & 0x40) matrix = saved[render.byte(pos + length) & 31];
				matrix = readNode(nodes.from(nodes.word(nodeList[first].offset))).then(matrix);
				if (command & 0x20) saved[render.byte(pos + 4) & 31] = matrix;
				break;
			}

			case 0x09: // These follow more than one node. As long as nothing moves, they are where they were made.
				saved[first & 31] = matrix = Matrix();
				break;

			case 0x0B: {
				const float change = command & 0x20 ? 1 / size : size;
				matrix = Matrix::resize(change, change, change).then(matrix);
				break;
			}
		}

		pos += 1 + length;
	}

	return !this->parts.empty();
}

bool NitroTextures::load(const std::vector<u8> &file) {
	this->textureFormats.clear();
	this->paletteOffsets.clear();

	const Data data = findSection(file, "TEX0");
	if (!data.size) return false;

	const u32 compressedSize = data.half(0x1C) * 8;
	this->textures = data.copy(data.word(0x14), data.half(0x0C) * 8);
	this->compressed = data.copy(data.word(0x24), compressedSize);
	this->compressedInfo = data.copy(data.word(0x28), compressedSize / 2);
	this->palettes = data.copy(data.word(0x38), (data.word(0x30) & 0xFFFF) * 8);

	for (const Entry &entry : readList(data, data.half(0x0E))) this->textureFormats[entry.name] = data.word(entry.offset);
	for (const Entry &entry : readList(data, data.word(0x34))) this->paletteOffsets[entry.name] = data.half(entry.offset) * 8;

	return !this->textureFormats.empty() && !this->palettes.empty();
}
