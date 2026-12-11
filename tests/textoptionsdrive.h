#pragma once
// For the tests of the Text Options box (the same box in all four programs): opens it through a window's own command, sets what a test asks for by the box's field names, and presses OK.
#include "withdialog.h"

#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QStandardItemModel>

namespace textoptions {


template<class T> T *field(QDialog *d, const char *name)
{
    T *w = d->findChild<T *>(QString::fromLatin1(name));
    Q_ASSERT(w);
    return w;
}

// The command (shape.textOptions or object.textOptions) opened, `fill` run on the box, OK pressed.
inline void drive(const std::function<void()> &open, const std::function<void(QDialog *)> &fill, bool accept = true)
{
    withDialog(open, QStringLiteral("textOptionsDialog"), fill, accept);
}
inline void drive(QAction *command, const std::function<void(QDialog *)> &fill, bool accept = true)
{
    QTRY_VERIFY(command->isEnabled());
    drive([&] { command->trigger(); }, fill, accept);
}

// What a choice of the fit box is: enabled or off.
inline bool choiceOn(QComboBox *box, int index)
{
    auto *model = qobject_cast<QStandardItemModel *>(box->model());
    return model && model->item(index)->isEnabled();
}

// Sets only the fit (0 leave, 1 shrink, 2 make the shape fit, 3 Best Fit).
template<class Opener> void setFit(Opener command, int how)
{
    drive(command, [how](QDialog *d) { field<QComboBox>(d, "textFit")->setCurrentIndex(how); });
}

// The fit the box shows now (it is canceled).
template<class Opener> int shownFit(Opener command)
{
    int shown = -2;
    drive(command, [&](QDialog *d) { shown = field<QComboBox>(d, "textFit")->currentIndex(); }, false);
    return shown;
}

} // namespace textoptions
