#pragma once
// For every app's test of the Paper group of its Print page (the column is libs/shell/app/printpage.cpp's PrintColumn; each app fills it with its own boxes): the group's note
// on its heading's line, and the paper beside the Turned box where an app has both.
#include <QComboBox>
#include <QFrame>
#include <QLabel>
#include <QStyle>
#include <QStyleOptionComboBox>
#include <QtTest>

namespace printpaper {

// The Paper group's note (`note`, such as "(as each slide says unless changed)") is on the heading's line and in one line, as wide as its words, not wrapped in a narrow column
// beside the heading. `root` holds the Print page, shown.
inline void checkTheNoteIsOnTheHeadingsLine(QWidget *root, const QString &note)
{
    QLabel *heading = nullptr, *noteLabel = nullptr;
    QTRY_VERIFY([&] {
        for (QLabel *l : root->findChildren<QLabel *>()) {
            if (l->property("sectionHeading").toBool() && l->text() == QStringLiteral("PAPER") && l->isVisible()) heading = l;
            if (l->property("note").toBool() && l->text() == note && l->isVisible()) noteLabel = l;
        }
        return heading && noteLabel;
    }());
    QVERIFY2(noteLabel->width() >= noteLabel->fontMetrics().horizontalAdvance(noteLabel->text()), "the note has the width its words need");
    QVERIFY2(noteLabel->height() <= noteLabel->fontMetrics().lineSpacing() + 4, "the note is one line");
    QVERIFY2(noteLabel->mapTo(root, QPoint(0, 0)).y() - heading->mapTo(root, QPoint(0, 0)).y() < heading->height(), "the note is on the heading's line");
    QVERIFY2(noteLabel->mapTo(root, QPoint(0, 0)).x() > heading->mapTo(root, QPoint(0, 0)).x(), "the note follows the heading");
}

// The paper (a label saying what the document has, or a box to choose it from) is a framed box the height of the Turned box and on its row, and holds the whole of its words.
inline void checkThePaperIsABoxBesideTurned(QWidget *root)
{
    auto *turned = root->findChild<QComboBox *>(QStringLiteral("printOrientation"));
    auto *paper = root->findChild<QWidget *>(QStringLiteral("printPaper"));
    QVERIFY(turned && paper);
    QTRY_VERIFY(paper->isVisible() && turned->isVisible());
    QString words;
    int room = 0;
    if (auto *label = qobject_cast<QLabel *>(paper)) {
        QTRY_VERIFY(!label->text().isEmpty());
        QVERIFY2(label->frameShape() != QFrame::NoFrame, "the paper is shown in a box like the boxes beside it");
        words = label->text();
        room = label->contentsRect().width();
    } else {
        auto *box = qobject_cast<QComboBox *>(paper);
        QVERIFY2(box, "the paper is a label or a box to choose from");
        words = box->currentText();
        QStyleOptionComboBox option;
        option.initFrom(box);
        option.editable = box->isEditable();
        option.currentText = words;
        room = box->style()->subControlRect(QStyle::CC_ComboBox, &option, QStyle::SC_ComboBoxEditField, box).width();
    }
    QVERIFY(!words.isEmpty());
    QCOMPARE(paper->height(), turned->height());
    QCOMPARE(paper->mapTo(root, QPoint(0, 0)).y(), turned->mapTo(root, QPoint(0, 0)).y());
    QVERIFY2(paper->mapTo(root, QPoint(0, 0)).x() > turned->mapTo(root, QPoint(0, 0)).x(), "the paper is beside the Turned box");
    QVERIFY2(room >= paper->fontMetrics().horizontalAdvance(words), qPrintable(QStringLiteral("the box has %1 pixels for \"%2\", %3 wide").arg(room).arg(words).arg(paper->fontMetrics().horizontalAdvance(words))));
}

} // namespace printpaper
