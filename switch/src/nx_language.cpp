// The European ROM's languages, played on the North American recompilation. Mario Party 3's messages are an archive
// of banks, each a file of the file system's kind (size, packing, data: LZSS), each bank a count, a table of offsets
// and the messages. Mario Party 3 (Europe) (En,Fr,De,Es) has one archive a language, of 102 banks: the North American
// archive's 101 in the same order with one more at 67 (its language selection screen). In them the messages are the
// North American ones in the same order, but for three banks: 75 and 100 (the credits) have more at their ends, and the
// North American bank 90 has an empty message at 16 that the European one leaves out. (The North American ROM also
// holds German, French, Italian and Spanish archives, which its gLanguageIndex picks, left from an earlier layout:
// their banks are not the North American ones.) So the European ROM need not be recompiled: with it beside the North
// American one, its German, French and Spanish archives are rebuilt in the North American order, their banks stored
// unpacked, and added to the ROM the game reads, past its end (on_init, before the game starts); the game's message
// module is then pointed at the chosen one.
//
// The message module (func_80036414, from the boot's func_8005A6B0 with the archive gLanguageIndex picks) keeps the
// archive's ROM address at 0x800B1A40, its count at 0x800B1A44 and a copy of its table of offsets (from the archive's
// start) at the address in 0x800B1A48; each bank is read from the base plus its offset (func_80036448). Changing the
// language writes the base and the table, from the game's own thread (the input poll), whenever the base is not the
// chosen archive's. A message on screen keeps its language until it is read again. The North American font already
// has the letters with accents (it is the European ROM's), so the text needs nothing else.
//
// General > Language: Auto (the console's language: German, French or Spanish, otherwise English), English (the North
// American text), Deutsch, Français, Español. Shown only with a European ROM in the program's folder. The pictures with
// words (title logos and such) stay in English.

#include <switch.h>

#include <atomic>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <span>
#include <utility>
#include <string>
#include <variant>
#include <vector>

#include "recomp.h"
#include "librecomp/config.hpp"
#include "librecomp/game.hpp"


#ifndef MP_DIR
#define MP_DIR "sdmc:/switch/" NX_APP_ID
#endif

namespace {
    enum class Language : uint32_t { Auto, English, German, French, Spanish };

    const std::string language_option = "nx_language";
    const std::vector<recomp::config::ConfigOptionEnumOption> language_options = {
        {(uint32_t)Language::Auto, "Auto", "Auto"},
        {(uint32_t)Language::English, "English", "English"},
        {(uint32_t)Language::German, "German", "Deutsch"},
        {(uint32_t)Language::French, "French", "Fran\xc3\xa7" "ais"},
        {(uint32_t)Language::Spanish, "Spanish", "Espa\xc3\xb1ol"},
    };

    constexpr uint32_t BankCount = 101, EuBankCount = 102;
    constexpr uint32_t UsArchive = 0x121CAA0;
    // The European ROM's archives after its English one (0x120D880): German, French, Spanish, and where they end.
    constexpr uint32_t EuArchives[3] = { 0x1226B30, 0x1240B10, 0x125A760 };
    constexpr uint32_t EuFrom = 0x1226B30, EuTo = 0x1273E80;
    // The European bank of each North American one: the same, past the language screen's at 67.
    uint32_t eu_bank(uint32_t i) {
        return i < 67 ? i : i + 1;
    }
    // Where the added archives go in the ROM the game reads: past the North American ROM's 32 MiB.
    constexpr uint32_t AddedAt = 0x02000000;
    const gpr ArchiveBase = (gpr)(int32_t)0x800B1A40;
    const gpr ArchiveCount = (gpr)(int32_t)0x800B1A44;
    const gpr ArchiveTable = (gpr)(int32_t)0x800B1A48;

    std::filesystem::path eu_rom;
    std::atomic<uint32_t> chosen{(uint32_t)Language::Auto};
    // The added archives' ROM addresses by language (German, French, Spanish), 0 if not added.
    uint32_t added_at[3] = {};
    uint8_t *game_rdram = nullptr;
    u64 last_check = 0;

    uint32_t be32(const std::vector<uint8_t>& b, size_t at) {
        return (uint32_t)b[at] << 24 | (uint32_t)b[at + 1] << 16 | (uint32_t)b[at + 2] << 8 | b[at + 3];
    }

    uint32_t be32(std::span<const uint8_t> b, size_t at) {
        return (uint32_t)b[at] << 24 | (uint32_t)b[at + 1] << 16 | (uint32_t)b[at + 2] << 8 | b[at + 3];
    }

    // A ROM's bytes in .z64 order, whatever order the file has (.v64 swaps halfwords, .n64 words).
    void to_z64(std::vector<uint8_t>& b) {
        if (b.size() < 4)
            return;
        if (b[0] == 0x37) {
            for (size_t i = 0; i + 1 < b.size(); i += 2)
                std::swap(b[i], b[i + 1]);
        } else if (b[0] == 0x40) {
            for (size_t i = 0; i + 3 < b.size(); i += 4) {
                std::swap(b[i], b[i + 3]);
                std::swap(b[i + 1], b[i + 2]);
            }
        }
    }

    // Bytes [from, from + size) of a ROM file, in .z64 order (from and size multiples of 4).
    std::vector<uint8_t> read_rom_range(const std::filesystem::path& path, uint32_t from, uint32_t size) {
        std::vector<uint8_t> out;
        FILE *f = fopen(path.string().c_str(), "rb");
        if (f == nullptr)
            return out;
        uint8_t first = 0;
        if (fread(&first, 1, 1, f) == 1 && fseek(f, from, SEEK_SET) == 0) {
            out.resize(size);
            out.resize(fread(out.data(), 1, size, f));
            if (first == 0x37) {
                for (size_t i = 0; i + 1 < out.size(); i += 2)
                    std::swap(out[i], out[i + 1]);
            } else if (first == 0x40) {
                for (size_t i = 0; i + 3 < out.size(); i += 4) {
                    std::swap(out[i], out[i + 3]);
                    std::swap(out[i + 1], out[i + 2]);
                }
            }
        }
        fclose(f);
        return out;
    }

    std::vector<uint8_t> read_file(const std::filesystem::path& path, size_t limit) {
        std::vector<uint8_t> out;
        FILE *f = fopen(path.string().c_str(), "rb");
        if (f == nullptr)
            return out;
        fseek(f, 0, SEEK_END);
        long size = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (size > 0) {
            out.resize(limit != 0 && (size_t)size > limit ? limit : (size_t)size);
            out.resize(fread(out.data(), 1, out.size(), f));
        }
        fclose(f);
        return out;
    }

    // The first ROM in the program's folder whose header is Mario Party 3's European one (NMVP).
    std::filesystem::path find_eu_rom() {
        std::error_code ec;
        for (const auto& entry : std::filesystem::directory_iterator(MP_DIR, ec)) {
            std::string ext = entry.path().extension().string();
            for (char& c : ext)
                c = (char)std::tolower((unsigned char)c);
            if (!entry.is_regular_file(ec) || (ext != ".z64" && ext != ".n64" && ext != ".v64"))
                continue;
            std::vector<uint8_t> h = read_file(entry.path(), 0x40);
            if (h.size() < 0x40)
                continue;
            to_z64(h);
            if (std::memcmp(h.data() + 0x20, "MarioParty3", 11) == 0 && std::memcmp(h.data() + 0x3B, "NMVP", 4) == 0)
                return entry.path();
        }
        return {};
    }

    uint32_t as_enum(const recomp::config::ConfigValueVariant& value, uint32_t fallback) {
        if (const uint32_t *v = std::get_if<uint32_t>(&value))
            return *v;
        return fallback;
    }

    Language console_language() {
        static int cached = -1;
        if (cached < 0) {
            cached = (int)Language::English;
            u64 code = 0;
            SetLanguage lang;
            if (R_SUCCEEDED(setInitialize())) {
                if (R_SUCCEEDED(setGetSystemLanguage(&code)) && R_SUCCEEDED(setMakeLanguage(code, &lang))) {
                    if (lang == SetLanguage_DE)
                        cached = (int)Language::German;
                    else if (lang == SetLanguage_FR || lang == SetLanguage_FRCA)
                        cached = (int)Language::French;
                    else if (lang == SetLanguage_ES || lang == SetLanguage_ES419)
                        cached = (int)Language::Spanish;
                }
                setExit();
            }
        }
        return (Language)cached;
    }

    // The archive the game should read now.
    uint32_t wanted_archive() {
        Language lang = (Language)chosen.load();
        if (lang == Language::Auto)
            lang = console_language();
        const int n = lang == Language::German ? 0 : lang == Language::French ? 1 : lang == Language::Spanish ? 2 : -1;
        return n >= 0 && added_at[n] != 0 ? added_at[n] : UsArchive;
    }

    const char* archive_name(uint32_t at) {
        static const char* const names[3] = { "German", "French", "Spanish" };
        for (int i = 0; i < 3; i++)
            if (added_at[i] != 0 && at == added_at[i])
                return names[i];
        return "English";
    }

    // The file system's LZSS (DecodeData's type 1): flag bytes, 1 KiB window from 0x3BE.
    std::vector<uint8_t> unpack_lz(const uint8_t *src, size_t avail, size_t size) {
        std::vector<uint8_t> out;
        out.reserve(size);
        uint8_t win[1024] = {};
        size_t wp = 0x3BE, i = 0;
        while (out.size() < size && i < avail) {
            const uint8_t flags = src[i++];
            for (int bit = 0; bit < 8 && out.size() < size && i < avail; bit++) {
                if (flags & (1 << bit)) {
                    const uint8_t c = src[i++];
                    out.push_back(c);
                    win[wp] = c;
                    wp = (wp + 1) & 0x3FF;
                } else {
                    if (i + 1 >= avail)
                        return {};
                    const uint8_t b1 = src[i], b2 = src[i + 1];
                    i += 2;
                    const size_t off = b1 | ((b2 & 0xC0) << 2), n = (b2 & 0x3F) + 3;
                    for (size_t k = 0; k < n && out.size() < size; k++) {
                        const uint8_t c = win[(off + k) & 0x3FF];
                        out.push_back(c);
                        win[wp] = c;
                        wp = (wp + 1) & 0x3FF;
                    }
                }
            }
        }
        return out.size() == size ? out : std::vector<uint8_t>{};
    }

    void put32(std::vector<uint8_t>& b, size_t at, uint32_t v) {
        b[at] = v >> 24; b[at + 1] = v >> 16; b[at + 2] = v >> 8; b[at + 3] = v;
    }

    // A European archive (at `at` in `eu`, which starts at EuFrom) rebuilt in the North American order, as a file of
    // the archive's kind: the count, the table, then each bank stored unpacked. Empty if it is not as expected.
    std::vector<uint8_t> rebuild(const std::vector<uint8_t>& eu, uint32_t at) {
        const size_t base = at - EuFrom;
        if (base + 4 + 4 * EuBankCount > eu.size() || be32(eu, base) != EuBankCount)
            return {};
        std::vector<uint8_t> out(4 + 4 * BankCount, 0);
        put32(out, 0, BankCount);
        for (uint32_t i = 0; i < BankCount; i++) {
            const size_t file = base + be32(eu, base + 4 + 4 * eu_bank(i));
            if (file + 8 > eu.size() || be32(eu, file + 4) != 1)
                return {};
            std::vector<uint8_t> bank = unpack_lz(eu.data() + file + 8, eu.size() - file - 8, be32(eu, file));
            if (bank.size() < 4)
                return {};
            if (i == 90) {
                // The North American bank's empty message at 16 (00 02 00 00), which the European one leaves out: put
                // back, or each message from 16 on would be read one too early. The table grows by an entry, so the
                // messages move 4 bytes on, and the empty one goes at the end.
                const uint32_t count = be32(bank, 0);
                const size_t old_table = 4 + 4 * (size_t)count;
                if (count < 17 || bank.size() < old_table)
                    return {};
                std::vector<uint8_t> grown(old_table + 4);
                put32(grown, 0, count + 1);
                grown.insert(grown.end(), bank.begin() + old_table, bank.end());
                const uint32_t empty_at = (uint32_t)grown.size();
                for (uint32_t m = 0; m <= count; m++) {
                    const uint32_t off = m < 16 ? be32(bank, 4 + 4 * m) + 4 : m == 16 ? empty_at
                                                                                 : be32(bank, 4 + 4 * (m - 1)) + 4;
                    put32(grown, 4 + 4 * m, off);
                }
                const uint8_t empty[4] = { 0x00, 0x02, 0x00, 0x00 };
                grown.insert(grown.end(), empty, empty + 4);
                bank = std::move(grown);
            }
            while (bank.size() & 3)
                bank.push_back(0);
            const size_t file_at = out.size();
            put32(out, 4 + 4 * i, (uint32_t)file_at);
            out.resize(file_at + 8 + bank.size(), 0);
            put32(out, file_at, (uint32_t)bank.size());
            put32(out, file_at + 4, 0); // not packed
            std::memcpy(out.data() + file_at + 8, bank.data(), bank.size());
        }
        return out;
    }
}

void nx_language_add_option(recomp::config::Config& general) {
    eu_rom = find_eu_rom();
    if (eu_rom.empty())
        return;
    printf("[nx] European ROM for its languages: %s\n", eu_rom.string().c_str());
    general.add_enum_option(
        language_option,
        "Language",
        "The language of the game's text, from the European ROM beside the game. <recomp-color primary>Auto"
        "</recomp-color> follows the console's language (German, French or Spanish, otherwise English). "
        "Pictures with words "
        "in them stay in English.",
        language_options,
        (uint32_t)Language::Auto);
    general.add_option_change_callback(language_option,
        [](recomp::config::ConfigValueVariant cur_value, recomp::config::ConfigValueVariant,
            recomp::config::OptionChangeContext change_context) {
            if (change_context != recomp::config::OptionChangeContext::Temporary)
                chosen.store(as_enum(cur_value, (uint32_t)Language::Auto));
        });
}

// The game's RDRAM, for the other parts of the port that read the game's state (nx_textures.cpp); null until it runs.
uint8_t *nx_game_rdram() {
    return game_rdram;
}

// The game entry's on_init_callback (main.cpp): after the runtime loaded the North American ROM, before the game runs.
void nx_language_on_init(uint8_t *rdram, recomp_context *) {
    game_rdram = rdram;
    // A restart (recomp::restart_game) loads the stored ROM again, without the added archives: add them again.
    for (uint32_t& at : added_at)
        at = 0;
    if (eu_rom.empty())
        return;
    const std::vector<uint8_t> eu = read_rom_range(eu_rom, EuFrom, EuTo - EuFrom);
    const std::span<const uint8_t> own = recomp::get_rom();
    if (eu.size() != EuTo - EuFrom || own.size() < UsArchive + 8 || own.size() > AddedAt
        || be32(own, UsArchive) != BankCount) {
        printf("[nx] European ROM not used: its messages are not where Mario Party 3 (Europe) has them\n");
        return;
    }
    std::vector<uint8_t> built[3];
    size_t total = 0;
    for (int i = 0; i < 3; i++) {
        built[i] = rebuild(eu, EuArchives[i]);
        if (built[i].empty()) {
            printf("[nx] European ROM not used: its archive %d is not as Mario Party 3 (Europe) has it\n", i);
            return;
        }
        total += (built[i].size() + 15) & ~(size_t)15;
    }
    std::vector<uint8_t> rom(AddedAt + total, 0);
    std::memcpy(rom.data(), own.data(), own.size());
    size_t at = AddedAt;
    for (int i = 0; i < 3; i++) {
        std::memcpy(rom.data() + at, built[i].data(), built[i].size());
        added_at[i] = (uint32_t)at;
        at += (built[i].size() + 15) & ~(size_t)15;
    }
    recomp::set_rom_contents(std::move(rom));
    printf("[nx] German, French and Spanish messages added at 0x%X\n", AddedAt);
}

// From the input poll, on the game's thread: points the message module at the chosen bank once it has read one.
bool combined_guest_running(); // Star Roll Trilogy: src/combined.cpp

void nx_language_poll() {
    // A guest's RDRAM in place (Star Roll Trilogy): MP3's addresses mean nothing there.
    if (combined_guest_running())
        return;
    if (game_rdram == nullptr || added_at[0] == 0)
        return;
    const u64 now = armGetSystemTick();
    if (armTicksToNs(now - last_check) < 100000000ull)
        return;
    last_check = now;
    uint8_t *rdram = game_rdram;
    const uint32_t base = (uint32_t)MEM_W(0, ArchiveBase);
    const uint32_t table = (uint32_t)MEM_W(0, ArchiveTable);
    bool known = base == UsArchive;
    for (uint32_t a : added_at)
        known = known || base == a;
    if (!known || (table >> 24) != 0x80 || (uint32_t)MEM_W(0, ArchiveCount) != BankCount)
        return; // not read yet, or not the module's (another language's archive, or not English)
    const uint32_t want = wanted_archive();
    if (base == want)
        return;
    const std::span<const uint8_t> rom = recomp::get_rom();
    for (uint32_t i = 0; i < BankCount; i++)
        MEM_W(i * 4, (gpr)(int32_t)table) = (int32_t)be32(rom, want + 4 + i * 4);
    MEM_W(0, ArchiveBase) = (int32_t)want;
    printf("[nx] messages: %s\n", archive_name(want));
}
