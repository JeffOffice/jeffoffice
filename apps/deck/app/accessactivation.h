// Tells an object, once, that a screen reader or other assistive tool has started (the work for one is not done before).
#pragma once

#include <QAccessible>
#include <QMetaObject>
#include <QObject>
#include <functional>

namespace jp {

class AccessActivation : public QAccessible::ActivationObserver {
public:
    // `then` runs on `context`'s thread, soon after an assistive tool becomes active.
    AccessActivation(QObject *context, std::function<void()> then) : m_context(context), m_then(std::move(then)) { QAccessible::installActivationObserver(this); }
    ~AccessActivation() override { QAccessible::removeActivationObserver(this); }
    AccessActivation(const AccessActivation &) = delete;
    AccessActivation &operator=(const AccessActivation &) = delete;
    void accessibilityActiveChanged(bool active) override
    {
        if (active) QMetaObject::invokeMethod(m_context, m_then, Qt::QueuedConnection);
    }

private:
    QObject *m_context;
    std::function<void()> m_then;
};

}
