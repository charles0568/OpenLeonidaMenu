#include "ol/game_text.hpp"

#include "core/hash_table.hpp"
#include "core/host.hpp"
#include "ol/memory.hpp"
#include "ol/offsets.hpp"

namespace ol {

namespace {

constexpr uint32_t mostFiles = 0x10000;

struct FileList {
    uintptr_t entries;
    uint64_t unknown;
    uint32_t count;
};

struct FileEntry {
    uintptr_t file; /* 0 while it is not loaded */
    uint64_t key;
};

struct Slot {
    uint64_t key;
    uintptr_t text;
};

static_assert(sizeof(HashTable<Slot>::Group) == 0x110, "a group must match the game");

/* The game has two kinds of texts: a plain one, and one with several forms, such as with an article. */
struct Text {
    uint64_t kind;
    uint64_t textOrCount;
    uintptr_t forms;
};

static_assert(sizeof(AddedText) >= sizeof(Text), "the game reads one where it expects the other");

/* The table comes after a list of the blocks of memory that the file has. */
HashTable<Slot> tableOf(uintptr_t file) {
    const uintptr_t header = memory::readPointer(file + 0x8);
    const auto blocks = memory::read<uint32_t>(header + 0x8);
    if (header == 0 || blocks == 0 || blocks > 8) {
        return {0, 0};
    }
    return HashTable<Slot>(memory::read<HashTablePlace>(header + 0x10 + (blocks * sizeof(uintptr_t))));
}

/* Where the pointer to its characters is. */
uintptr_t charactersOf(uintptr_t address) {
    const auto text = memory::read<Text>(address);
    if (text.kind == addresses::textPlain.get()) {
        return address + offsetof(Text, textOrCount);
    }
    if (text.kind == addresses::textForms.get() && text.textOrCount != 0) {
        return text.forms;
    }
    return 0;
}

} // namespace

uintptr_t TextFile::placeOf(uint32_t key) const {
    const uintptr_t text = HashTable<Slot>(first_, groups_).find(key).text;
    return text != 0 ? charactersOf(text) : 0;
}

const char *TextFile::text(uint32_t key) const {
    const uintptr_t place = placeOf(key);
    return place != 0 ? reinterpret_cast<const char *>(memory::readPointer(place)) : nullptr;
}

TextFile TextFile::with(uint32_t key) {
    if (key == 0 || !areKnown(needs<addresses::textFiles, addresses::textPlain, addresses::textForms>)) {
        return {};
    }
    const auto files = memory::read<FileList>(addresses::textFiles.get());
    for (uint32_t i = 0; i < files.count && i < mostFiles; i++) {
        const auto entry = memory::read<FileEntry>(files.entries + (i * sizeof(FileEntry)));
        if (entry.file == 0) {
            continue;
        }
        const HashTable<Slot> table = tableOf(memory::readPointer(entry.file + 0x10));
        const TextFile file(table.first(), table.groups());
        if (file.text(key)) {
            return file;
        }
    }
    return {};
}

const char *gameText(uint32_t key) {
    return TextFile::with(key).text(key);
}

void TextReplacement::show(uint32_t key, const char *text) {
    if (key == key_ && text == text_) {
        return;
    }
    undo();
    const uintptr_t place = TextFile::with(key).placeOf(key);
    const uintptr_t before = place != 0 ? memory::readPointer(place) : 0;
    if (before != 0 && memory::write<uintptr_t>(place, reinterpret_cast<uintptr_t>(text))) {
        before_ = before;
    }
    key_ = key;
    text_ = text;
}

/* The game may have loaded its texts again since, and then there is nothing to undo. */
void TextReplacement::undo() {
    if (before_ != 0) {
        const uintptr_t place = TextFile::with(key_).placeOf(key_);
        if (place != 0 && memory::readPointer(place) == reinterpret_cast<uintptr_t>(text_)) {
            memory::write<uintptr_t>(place, before_);
        }
    }
    *this = {};
}

/* The game may look for a text at any time, so the entry is complete before its tag says that it is there. */
void AddedText::show(const TextFile &file, uint32_t key, const char *text) {
    if (key != key_) {
        undo();
    }
    const HashTable<Slot> table(file.first_, file.groups_);
    if (table.find(key).text != 0) {
        text_ = key == key_ ? text : text_;
        return;
    }
    const HashTable<Slot>::Place place = table.freePlaceFor(key);
    if (place.slot == 0) {
        return;
    }
    kind_ = addresses::textPlain.get();
    text_ = text;
    key_ = key;
    if (memory::write<Slot>(place.slot, {.key = key, .text = reinterpret_cast<uintptr_t>(this)})) {
        __atomic_thread_fence(__ATOMIC_RELEASE);
        memory::write<uint8_t>(place.tag, static_cast<uint8_t>(key & 0x7fU));
    }
}

/* The game may have loaded its texts again since, and then there is nothing to undo. */
void AddedText::undo() {
    const TextFile file = TextFile::with(key_);
    const HashTable<Slot>::Place place = HashTable<Slot>(file.first_, file.groups_).placeOf(key_);
    if (place.slot != 0 && memory::read<Slot>(place.slot).text == reinterpret_cast<uintptr_t>(this)) {
        memory::write<uint8_t>(place.tag, HashTable<Slot>::Group::empty);
    }
    *this = {};
}

} // namespace ol
