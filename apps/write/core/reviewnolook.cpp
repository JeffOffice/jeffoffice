#include "core/reviewnolook.h"

#include "core/writedoc.h"

namespace jp::write {

namespace {
const char kCountProperty[] = "reviewRejectedWithoutEarlierLook";
}

void noteRejectedWithoutEarlierLook(WriteDoc &doc, int count)
{
    if (count > 0) doc.setProperty(kCountProperty, doc.property(kCountProperty).toInt() + count);
}

int takeRejectedWithoutEarlierLook(WriteDoc &doc)
{
    const int count = doc.property(kCountProperty).toInt();
    if (count != 0) doc.setProperty(kCountProperty, 0);
    return count;
}

} // namespace jp::write
