#include "core/update_box.hpp"

#include "core/host.hpp"
#include "core/shared.hpp"
#include "ol/theme.hpp"
#include "ol/update.hpp"
#include "ol_version.hpp"

namespace ol {

void requestUpdateCheck() {
    host()->shared->update.isWanted = config.updateCheck ? 1 : 0;
}

int32_t newestVersion() {
    if (!config.updateCheck) {
        return newest::notAsked;
    }
    return host() && host()->shared ? host()->shared->update.newest : newest::notKnownYet;
}

bool hasNewerVersion() {
    return isNewer(newestVersion(), versionNumber(version::menu));
}

} // namespace ol
