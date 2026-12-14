#pragma once
// A test that opens and saves files leaves the Recent list as it found it.
#include "app/settings.h"

#include <QStringList>

namespace jptest {

struct RecentGuard {
    QStringList atStart = jp::Settings::get().recentFiles();
    ~RecentGuard()
    {
        for (const QString &path : jp::Settings::get().recentFiles())
            if (!atStart.contains(path)) jp::Settings::get().removeRecentFile(path);
    }
};

} // namespace jptest
