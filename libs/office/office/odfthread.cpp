#include "office/odfthread.h"

#include <QHash>

namespace jp::office::odfthread {

QString attributes(const QString &parent, bool resolved)
{
    QString out;
    auto esc = [](QString s) {
        s.replace(QLatin1Char('&'), QLatin1String("&amp;")).replace(QLatin1Char('<'), QLatin1String("&lt;")).replace(QLatin1Char('>'), QLatin1String("&gt;")).replace(QLatin1Char('"'), QLatin1String("&quot;"));
        return s;
    };
    if (resolved) out += QStringLiteral(" loext:resolved=\"true\"");
    if (!parent.isEmpty()) out += QStringLiteral(" loext:parent-name=\"") + esc(parent) + QLatin1Char('"');
    return out;
}

bool isResolved(const QString &value)
{
    const QString v = value.trimmed();
    return v == QLatin1String("true") || v == QLatin1String("1");
}

std::vector<int> parentsOf(const std::vector<Link> &links)
{
    const size_t n = links.size();
    std::vector<int> parent(n, -1);
    QHash<QString, int> byName;
    byName.reserve(qsizetype(n));
    for (size_t i = 0; i < n; ++i)
        if (!links[i].name.isEmpty() && !byName.contains(links[i].name)) byName.insert(links[i].name, int(i));
    for (size_t i = 0; i < n; ++i) {
        const QString &p = links[i].parent;
        if (p.isEmpty() || p.size() > kMaxNameChars) continue;
        const auto it = byName.constFind(p);
        if (it != byName.constEnd() && size_t(it.value()) != i) parent[i] = it.value();
    }
    // A loop: walk each chain once, marking the places on the walk; a chain that comes back to a place of its own walk has a loop, and every comment of the loop becomes a top one.
    std::vector<int> state(n, 0);   // 0 not walked, 1 on the present walk, 2 done
    for (size_t start = 0; start < n; ++start) {
        if (state[start] != 0) continue;
        std::vector<size_t> walk;
        int at = int(start);
        while (at >= 0 && state[size_t(at)] == 0) {
            state[size_t(at)] = 1;
            walk.push_back(size_t(at));
            at = parent[size_t(at)];
        }
        if (at >= 0 && state[size_t(at)] == 1) {
            // (`at` is where the loop begins: the loop is the walk from there on)
            size_t k = walk.size();
            while (k > 0 && int(walk[k - 1]) != at) --k;
            for (size_t j = k - 1; j < walk.size(); ++j) parent[walk[j]] = -1;
        }
        for (size_t w : walk) state[w] = 2;
    }
    return parent;
}

} // namespace jp::office::odfthread
