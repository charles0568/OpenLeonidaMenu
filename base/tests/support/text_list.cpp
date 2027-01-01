#include "check.hpp"
#include "game.hpp"

#include "core/language.hpp"
#include "ol/ol.hpp"

#include <iostream>
#include <set>
#include <string>
#include <utility>

/* For base/tools/texts.py (--texts): goes through all pages and writes the texts of the menu on them, one on each line,
 * behind the way to its page. Texts that are put together are not in the list. --names writes the names on them
 * instead, which a language may have in its section [texts.names]. */

using namespace ol;

namespace {

class TextList {
  public:
    explicit TextList(RowText::Kind kind) : kind_(kind) {}

    // NOLINTNEXTLINE(misc-no-recursion): it goes to each page once
    void visit(const Page &page, const std::string &way) {
        if (!seen_.emplace(&page, page.title.text()).second) {
            return;
        }
        const std::string start = way + '\t';
        write(start, page.title);
        open(page);
        for (const Item &item : page.items) {
            writeItem(start, item);
        }
        for (int32_t row = 0; row < page.items.size(); row++) {
            open(page); /* as another one may use the same room */
            if (page.items.contains(row) && page.items[row].kind() == ItemKind::Submenu) {
                const Page &next = page.items[row].page();
                visit(next, way + " > " + next.title.text());
            }
        }
    }

  private:
    static void open(const Page &page) {
        if (page.opened) {
            page.opened(page);
        }
    }

    void write(const std::string &start, const RowText &text) const {
        if (text.text() && text.kind() == kind_) {
            std::cout << start << text.text() << '\n';
        }
    }

    void writeItem(const std::string &start, const Item &item) const {
        write(start, item.labelText());
        write(start, item.explanationText());
        write(start, item.disabledReason());
        if (item.kind() == ItemKind::Number) {
            write(start, item.number().unit);
        } else if (item.kind() == ItemKind::Decimal) {
            write(start, item.decimal().unit);
        } else if (item.kind() == ItemKind::Choice) {
            const Names &names = item.choice().names;
            for (int32_t i = 0; i < names.size(); i++) {
                write(start, textAt(names, i));
            }
        }
    }

    RowText::Kind kind_;
    std::set<std::pair<const Page *, std::string>> seen_;
};

void list(RowText::Kind kind) {
    test::start();
    TextList(kind).visit(menuDefinition.firstPage, menuDefinition.firstPage.title.text());
}

const bool areTextsAdded = check::addCommand("--texts", [] { list(RowText::Kind::Menu); });
const bool areNamesAdded = check::addCommand("--names", [] { list(RowText::Kind::Name); });

} // namespace
