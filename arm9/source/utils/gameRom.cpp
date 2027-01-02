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

#include "gameRom.hpp"

#include <cstring>
#include <dirent.h>
#include <strings.h>

/* Where a dump can be. */
static const char *const drives[] = { "sd:", "fat:" };
static const char *const folders[] = { "/_nds/WildEdit/", "/", "/roms/nds/", "/roms/" };

static u32 read32(const u8 *data) { return data[0] | data[1] << 8 | data[2] << 16 | (u32)data[3] << 24; }

/* Many files start with "LZ77" and are compressed. Everything else is returned as it is. */
static std::vector<u8> decompress(std::vector<u8> &&data) {
	if (data.size() < 8 || memcmp(data.data(), "LZ77", 4) != 0 || data[4] != 0x10) return std::move(data);

	const u32 size = read32(&data[4]) >> 8;
	if (size > 1024 * 1024) return { };

	std::vector<u8> out;
	out.reserve(size);

	for (size_t pos = 8; out.size() < size;) {
		if (pos >= data.size()) return { };
		const u8 flags = data[pos++];

		for (int bit = 7; bit >= 0 && out.size() < size; bit--) {
			if (!(flags & (1 << bit))) {
				if (pos >= data.size()) return { };
				out.push_back(data[pos++]);
				continue;
			}

			/* Repeat something that was already there. */
			if (pos + 2 > data.size()) return { };
			const u32 length = (data[pos] >> 4) + 3, distance = ((data[pos] & 0xF) << 8 | data[pos + 1]) + 1;
			pos += 2;

			if (distance > out.size()) return { };
			for (u32 i = 0; i < length && out.size() < size; i++) out.push_back(out[out.size() - distance]);
		}
	}

	return out;
}

bool GameRom::find() {
	for (const char *drive : drives) {
		for (const char *folder : folders) {
			const std::string path = std::string(drive) + folder;
			std::vector<std::string> roms;

			DIR *dir = opendir(path.c_str());
			if (!dir) continue;

			while (const dirent *entry = readdir(dir)) {
				const size_t length = strlen(entry->d_name);
				if (length > 4 && strcasecmp(entry->d_name + length - 4, ".nds") == 0) roms.push_back(entry->d_name);
			}
			closedir(dir);

			for (const std::string &rom : roms) {
				if (this->open(path + rom)) return true;
			}
		}
	}

	return false;
}

bool GameRom::open(const std::string &path) {
	this->close();

	this->file = fopen(path.c_str(), "rb");
	if (!this->file) return false;

	fseek(this->file, 0, SEEK_END);
	this->size = ftell(this->file);

	u8 header[0x50];
	if (this->readAt(0, header, sizeof(header)) && memcmp(header + 0xC, "ADM", 3) == 0) {
		this->nameTable = read32(header + 0x40);
		this->nameTableSize = read32(header + 0x44);
		this->fileTable = read32(header + 0x48);
		this->fileTableSize = read32(header + 0x4C);

		if (this->nameTable < this->size && this->nameTableSize <= this->size - this->nameTable &&
			this->fileTable < this->size && this->fileTableSize <= this->size - this->fileTable) return true;
	}

	this->close();
	return false;
}

void GameRom::close() {
	if (this->file) fclose(this->file);
	this->file = nullptr;
}

bool GameRom::readAt(u32 offset, void *buffer, u32 length) {
	if (!this->file || offset > this->size || length > this->size - offset) return false;

	return fseek(this->file, offset, SEEK_SET) == 0 && fread(buffer, 1, length, this->file) == length;
}

/* Get the ID of a file or folder inside of a folder, -1 if it doesn't exist. */
int GameRom::findEntry(int folder, const std::string &name, bool isFolder) {
	u8 info[8];
	if (((u32)folder + 1) * 8 > this->nameTableSize || !this->readAt(this->nameTable + folder * 8, info, sizeof(info))) return -1;

	const u32 start = read32(info);
	if (start >= this->nameTableSize || fseek(this->file, this->nameTable + start, SEEK_SET) != 0) return -1;

	/* Every entry is the length, the name and for folders also their ID. */
	int fileID = info[4] | info[5] << 8;
	for (u32 left = this->nameTableSize - start; left > 0;) {
		const int type = fgetc(this->file);
		if (type <= 0) return -1; // End of the folder.

		const int length = type & 0x7F;
		char entry[0x80] = { 0 };
		u8 id[2] = { 0, 0 };
		if (fread(entry, 1, length, this->file) != (size_t)length) return -1;
		if ((type & 0x80) && fread(id, 1, 2, this->file) != 2) return -1;

		if (isFolder == ((type & 0x80) != 0) && name == entry) return isFolder ? (id[0] | id[1] << 8) & 0xFFF : fileID;
		if (!(type & 0x80)) fileID++;

		const u32 used = 1 + length + ((type & 0x80) ? 2 : 0);
		left = used < left ? left - used : 0;
	}

	return -1;
}

std::vector<u8> GameRom::read(const std::string &path) {
	if (!this->file) return { };

	int id = 0; // The root folder.
	for (size_t pos = 1, end; pos <= path.size(); pos = end + 1) {
		end = path.find('/', pos);
		const bool isFolder = end != std::string::npos;
		if (!isFolder) end = path.size();

		id = this->findEntry(id, path.substr(pos, end - pos), isFolder);
		if (id == -1) return { };
	}

	u8 range[8];
	if (((u32)id + 1) * 8 > this->fileTableSize || !this->readAt(this->fileTable + id * 8, range, sizeof(range))) return { };

	const u32 start = read32(range), end = read32(range + 4);
	if (start > end || end > this->size) return { };

	std::vector<u8> data(end - start);
	if (!this->readAt(start, data.data(), data.size())) return { };
	return decompress(std::move(data));
}

std::vector<std::vector<u8>> GameRom::unpack(const std::vector<u8> &archive) {
	std::vector<std::vector<u8>> files;
	if (archive.size() < 0x10 || memcmp(archive.data(), "NARC", 4) != 0) return files;

	/* Find the list of files and where they start. */
	u32 list = 0, listSize = 0, data = 0;
	for (u32 pos = 0x10; pos + 8 <= archive.size();) {
		const u32 length = read32(&archive[pos + 4]);
		if (length < 8 || length > archive.size() - pos) break;

		if (memcmp(&archive[pos], "BTAF", 4) == 0) {
			list = pos;
			listSize = length;
		} else if (memcmp(&archive[pos], "GMIF", 4) == 0) {
			data = pos + 8;
		}

		pos += length;
	}
	if (!list || !data || listSize < 12) return files;

	const u32 amount = archive[list + 8] | archive[list + 9] << 8;
	for (u32 i = 0; i < amount && 12 + (i + 1) * 8 <= listSize; i++) {
		const u32 start = read32(&archive[list + 12 + i * 8]), end = read32(&archive[list + 16 + i * 8]);
		if (start > end || end > archive.size() - data) return { };

		files.push_back(decompress(std::vector<u8>(archive.begin() + data + start, archive.begin() + data + end)));
	}

	return files;
}
