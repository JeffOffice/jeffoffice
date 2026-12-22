#include "app/zoombox.h"

#include "app/plaintext.h"
#include "app/uistyle.h"

#include <QAction>
#include <QCoreApplication>
#include <QDialog>
#include <QFormLayout>
#include <QMouseEvent>
#include <QSpinBox>
#include <algorithm>

namespace jp {

namespace {
// A whole percent that may be typed with a decimal sign (the locale's: a point or a comma) and with or without the "%": the part after the sign rounds the percent, where the plain
// box would take the sign for nothing and read 75.5 as 755. A number that rounds above the most is refused as it is typed, and one below the least waits for more digits.
class PercentSpin : public QSpinBox {
public:
    using QSpinBox::QSpinBox;

    QValidator::State validate(QString &input, int &) const override
    {
        bool ok = false;
        const int v = read(input, &ok);
        if (!ok) return QValidator::Invalid;
        return v > maximum() ? QValidator::Invalid : v < minimum() ? QValidator::Intermediate : QValidator::Acceptable;
    }
    int valueFromText(const QString &text) const override
    {
        bool ok = false;
        const int v = read(text, &ok);
        return ok ? v : value();
    }

private:
    // The percent in `text` (digits, at most one decimal sign, then digits), rounded; `ok` is false for anything else, and for no digits at all.
    int read(QString text, bool *ok) const
    {
        text = text.trimmed();
        if (text.endsWith(suffix())) text.chop(suffix().size());
        text = text.trimmed();
        const QString sign = locale().decimalPoint();
        const qsizetype at = text.indexOf(sign);
        const QString whole = at < 0 ? text : text.left(at), fraction = at < 0 ? QString() : text.mid(at + sign.size());
        auto digits = [](const QString &t) { return std::all_of(t.begin(), t.end(), [](QChar c) { return c >= QLatin1Char('0') && c <= QLatin1Char('9'); }); };
        *ok = !text.isEmpty() && whole.size() <= 6 && fraction.size() <= 6 && digits(whole) && digits(fraction) && !(whole.isEmpty() && fraction.isEmpty());
        if (!*ok) return 0;
        const int base = whole.toInt();
        return !fraction.isEmpty() && fraction[0] >= QLatin1Char('5') ? base + 1 : base;
    }
};
}

PercentLabel::PercentLabel(const QString &text, QAction *action) : QLabel(text), m_action(action)
{
    setCursor(Qt::PointingHandCursor);
    setToolTip(QCoreApplication::translate("jp::ZoomBox", "Click to type a zoom."));
}

void PercentLabel::mousePressEvent(QMouseEvent *e) { e->setAccepted(e->button() == Qt::LeftButton); }

void PercentLabel::mouseReleaseEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton && rect().contains(e->position().toPoint())) m_action->trigger();
}

int askZoomPercent(QWidget *parent, int now, int least, int most)
{
    QDialog dlg(parent);
    dlg.setObjectName(QStringLiteral("zoomDialog"));
    dlg.setWindowTitle(QCoreApplication::translate("jp::ZoomBox", "Zoom"));
    auto *form = new QFormLayout(&dlg);
    auto *percent = new PercentSpin(&dlg);
    percent->setObjectName(QStringLiteral("percent"));
    percent->setRange(least, most);
    percent->setSuffix(QStringLiteral("%"));
    percent->setValue(now);
    const QString label = QCoreApplication::translate("jp::ZoomBox", "Percent");
    form->addRow(label, percent);
    percent->setAccessibleName(fieldName(label));
    auto *buttons = new ButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    form->addRow(buttons);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    percent->setFocus();
    percent->selectAll();
    return dlg.exec() == QDialog::Accepted && percent->value() != now ? percent->value() : -1;
}

} // namespace jp
