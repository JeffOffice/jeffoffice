#pragma once
// For the tests of Save as Template over a template of the same name (JeffWrite, JeffCrunch, and JeffDeck ask it in libs/shell/app/filetasks.cpp): the questions it asks are answered
// as a person would, and what is in My Templates is compared before and after.
#include "app/filetasks.h"

#include <QAbstractButton>
#include <QApplication>
#include <QByteArray>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QInputDialog>
#include <QMap>
#include <QMessageBox>
#include <QString>
#include <QTimer>
#include <functional>

namespace jptest {

// Runs `save`, a Save as Template, and answers what it asks: the template's name with `name` and, when it asks whether to replace a template of that name, `answer`.
// Returns how many times it asked that; any other box is closed and counted in `others`.
inline int saveAsTemplateAnswering(const std::function<void()> &save, const QString &name, QMessageBox::StandardButton answer, int *others = nullptr)
{
    int asked = 0, other = 0;
    QTimer poll;
    QObject::connect(&poll, &QTimer::timeout, [&] {
        QWidget *top = QApplication::activeModalWidget();
        if (!top || !top->isVisible()) return;
        if (auto *input = qobject_cast<QInputDialog *>(top)) {
            input->setTextValue(name);
            input->accept();
        } else if (auto *box = qobject_cast<QMessageBox *>(top); box && box->icon() == QMessageBox::Question && box->button(answer)) {
            ++asked;
            box->button(answer)->click();
        } else if (auto *box = qobject_cast<QMessageBox *>(top)) {
            ++other;
            box->reject();
        }
    });
    poll.start(20);
    save();
    poll.stop();
    if (others) *others = other;
    return asked;
}

// Each file in My Templates, with its bytes and when it was last written: the same after a save only if nothing in it was written.
inline QMap<QString, QByteArray> myTemplatesAsTheyAre()
{
    QMap<QString, QByteArray> out;
    for (const QFileInfo &fi : QDir(jp::myTemplatesFolder()).entryInfoList(QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot)) {
        QFile f(fi.absoluteFilePath());
        out.insert(fi.fileName(), QByteArray::number(fi.lastModified().toMSecsSinceEpoch()) + ' ' + (f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray()));
    }
    return out;
}

} // namespace jptest
