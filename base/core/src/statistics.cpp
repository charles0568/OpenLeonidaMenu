#include "ol/statistics.hpp"

#include "core/asset_table.hpp"

namespace ol {

uintptr_t Statistics::find(Statistic statistic) const {
    constexpr uintptr_t idPlace = 0x8;
    constexpr uintptr_t numberPlace = 0x20;
    const GameList<uintptr_t> all(count_, list_);
    for (uint32_t i = 0; i < all.size(); i++) {
        const uintptr_t entry = all.at(i);
        if (memory::read<Statistic>(entry + idPlace) == statistic) {
            return entry + numberPlace;
        }
    }
    return 0;
}

} // namespace ol
