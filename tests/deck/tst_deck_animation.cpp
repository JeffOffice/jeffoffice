// JeffDeck's tests of animations: reading, painting, editing, and writing them.
#include "deckhelpers.h"
#include "app/lossywarning.h"
#include <QScopeGuard>
#include "app/effectsounds.h"
#include "app/deckdialogs.h"
#include "../withdialog.h"
#include "app/mediaplayer.h"
#include "app/slideclipboard.h"
#include "app/slidesorter.h"
#include "core/media.h"
#include "core/reuse.h"
#include "core/sections.h"
#include "app/theme.h"
#include "io/zip.h"
#include "core/effectmask.h"
#include "core/chartobject.h"
#include "sheet/chartedit.h"

#include <QClipboard>
#include <QMimeData>
#include <QGuiApplication>
#include <QInputDialog>
#include <QMessageBox>
#include <QListView>
#include <QStatusBar>
#include <QTimer>
#include <QUndoStack>

// The sound importers' total is lowered and their unpack count read for one test; both are put back.
struct SoundSeam {
    qint64 most = deck::gMostSoundBytes.load();
    SoundSeam(qint64 total = deck::gMostSoundBytes.load())
    {
        deck::gMostSoundBytes = total;
        deck::gSoundPartsUnpacked = 0;
    }
    ~SoundSeam()
    {
        deck::gMostSoundBytes = most;
        deck::gSoundPartsUnpacked = 0;
    }
};

// A window with one shape selected, at (40, 40), that the link box can be opened on; `file` is the one Other Sound… takes.
struct SoundBox {
    DeckWindow w;
    QString id;
    QString file;
    Editor *ed() { return w.editor(); }
    Item *shape() { return ed()->doc()->item(id); }
};

class DeckAnimationTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void initTestCase() { initDeckTestCase(); }

    // The hooks on painting a page (the show's animations) change nothing
    // while they are unset or only pass the drawing on; set, they are called
    // for the page's own objects (not the master's, and not a group's
    // children) and for the text of each object that has some.
    void rendererHooksChangeNothingUnset()
    {
        auto d = showDeck(2);
        Page &slide = *d->pages[0];
        auto inner = std::make_shared<ShapeItem>();
        inner->rect = QRectF(300, 380, 120, 80);
        inner->fill = Fill::solid(ColorRef::rgb(QColor(200, 60, 40)));
        auto group = std::make_shared<GroupItem>();
        group->children.push_back(inner);
        group->syncRect();
        slide.items.push_back(group);
        LayoutCache cache;
        const QImage plain = paintedSlide(d.get(), &cache, 0);
        QVERIFY(plain != paintedSlide(d.get(), &cache, 1));
        // Passed on, the page is the same picture.
        int arounds = 0, texts = 0;
        const QImage passed = paintedSlide(d.get(), &cache, 0, [&](PaintContext &ctx) {
            ctx.around = [&](QPainter *p, const Item &, const std::function<void(QPainter *)> &draw) {
                ++arounds;
                draw(p);
            };
            ctx.aroundText = [&](QPainter *p, const Item &, const StoryLayout &, int, const std::function<void(QPainter *)> &paintText) {
                ++texts;
                paintText(p);
            };
        });
        QCOMPARE(passed, plain);
        QCOMPARE(arounds, int(slide.items.size()));
        QVERIFY(texts >= 2);   // the title and the body; the group's shape has no text
        // Not passed on, the object is not drawn.
        const QImage without = paintedSlide(d.get(), &cache, 0, [&](PaintContext &ctx) {
            ctx.around = [&](QPainter *p, const Item &it, const std::function<void(QPainter *)> &draw) {
                if (&it != group.get()) draw(p);
            };
        });
        QVERIFY(without != plain);
        slide.items.pop_back();
        QCOMPARE(without, paintedSlide(d.get(), &cache, 0));
    }

    // One attribute animated from a value or formula to another.
    static QString animValues(int spid, const char *attribute, const char *from, const char *to, int ms)
    {
        return animXml("<p:anim calcmode='lin' valueType='num'><p:cBhvr additive='base'><p:cTn id='%1' dur='%2' fill='hold'/>%3<p:attrNameLst><p:attrName>%4</p:attrName></p:attrNameLst></p:cBhvr><p:tavLst><p:tav tm='0'><p:val><p:strVal val='%5'/></p:val></p:tav><p:tav tm='100000'><p:val><p:strVal val='%6'/></p:val></p:tav></p:tavLst></p:anim>")
            .arg(animId()).arg(ms).arg(animTarget(spid), QString::fromLatin1(attribute), QString::fromLatin1(from), QString::fromLatin1(to));
    }

    // Fly in from the left: x runs from half the shape's width off the slide's edge to where it is.
    static QString animFlyIn(int spid, int ms)
    {
        return animNode("entr", 2, 8, "clickEffect", 0,
                        {animShow(spid, true), animValues(spid, "ppt_x", "0-#ppt_w/2", "#ppt_x", ms), animValues(spid, "ppt_y", "#ppt_y", "#ppt_y", ms)});
    }

    static QString animFadeOut(int spid, int ms, const char *nodeType = "clickEffect", int delay = 0)
    {
        return animNode("exit", 10, 0, nodeType, delay, {animFilter(spid, "fade", false, ms), animShow(spid, false, ms - 1)});
    }

    static QString animWipe(int spid, const char *direction, bool entering, int ms)
    {
        return animNode(entering ? "entr" : "exit", 22, 8, "clickEffect", 0,
                        entering ? QStringList{animShow(spid, true), animFilter(spid, direction, true, ms)}
                                 : QStringList{animFilter(spid, direction, false, ms), animShow(spid, false, ms - 1)});
    }

    static QString animSpin(int spid, int ms, int degrees)
    {
        return animNode("emph", 8, 0, "clickEffect", 0,
                        {animXml("<p:animRot by='%1'><p:cBhvr><p:cTn id='%2' dur='%3' fill='hold'/>%4<p:attrNameLst><p:attrName>r</p:attrName></p:attrNameLst></p:cBhvr></p:animRot>")
                             .arg(degrees * 60000).arg(animId()).arg(ms).arg(animTarget(spid))});
    }

    static QString animGrow(int spid, int ms, int percent)
    {
        return animNode("emph", 6, 0, "clickEffect", 0,
                        {animXml("<p:animScale><p:cBhvr><p:cTn id='%1' dur='%2' fill='hold'/>%3</p:cBhvr><p:by x='%4' y='%4'/></p:animScale>")
                             .arg(animId()).arg(ms).arg(animTarget(spid)).arg(percent * 1000)});
    }

    static QString animPath(int spid, int ms, const char *path)
    {
        return animNode("path", 0, 0, "clickEffect", 0,
                        {animXml("<p:animMotion origin='layout' path='%1' pathEditMode='relative' rAng='0' ptsTypes='AA'><p:cBhvr><p:cTn id='%2' dur='%3' fill='hold'/>%4<p:attrNameLst><p:attrName>ppt_x</p:attrName><p:attrName>ppt_y</p:attrName></p:attrNameLst></p:cBhvr></p:animMotion>")
                             .arg(QString::fromLatin1(path)).arg(animId()).arg(ms).arg(animTarget(spid))});
    }

    // Play a movie: a step that shows nothing.
    static QString animMediaCall(int spid)
    {
        return animNode("mediacall", 1, 0, "clickEffect", 0,
                        {animXml("<p:cmd type='call' cmd='playFrom(0.0)'><p:cBhvr><p:cTn id='%1' dur='1' fill='hold'/>%2</p:cBhvr></p:cmd>").arg(animId()).arg(animTarget(spid))});
    }

    // Times a file writes as "inf" or "nan" are not times: they read as if they were not written, so nothing begins at the end of time and no
    // number the show works with is infinite.
    void animationIgnoresTimesThatAreNotNumbers()
    {
        QString xml = animTiming(animStep({animGroup(0, {animFadeIn(4, 500), animFlyIn(5, 400)})}));
        xml.replace(QStringLiteral("delay=\"0\""), QStringLiteral("delay=\"inf\""));
        xml.replace(QStringLiteral("dur=\"500\""), QStringLiteral("dur=\"inf\""));
        xml.replace(QStringLiteral("dur=\"400\""), QStringLiteral("dur=\"nan\""));
        xml.replace(QStringLiteral("fill=\"hold\""), QStringLiteral("fill=\"hold\" repeatCount=\"inf\" accel=\"nan\" decel=\"inf\" repeatDur=\"inf\""));
        QVERIFY(xml.contains(QStringLiteral("delay=\"inf\"")) && xml.contains(QStringLiteral("dur=\"nan\"")));
        const deck::Timeline tl = deck::readTimeline(xml);
        QVERIFY(!tl.steps.isEmpty());
        int seen = 0;
        for (const deck::Step &step : tl.steps) {
            QVERIFY(std::isfinite(step.duration()));
            for (const deck::Effect &e : step.effects) {
                QVERIFY2(std::isfinite(e.begin) && std::isfinite(e.repeat) && std::isfinite(e.end()), qPrintable(QString::number(e.begin)));
                for (const deck::Behavior &b : e.behaviors) {
                    const deck::Timing &t = b.timing;
                    QVERIFY2(std::isfinite(t.begin) && std::isfinite(t.duration) && std::isfinite(t.accel) && std::isfinite(t.decel) && std::isfinite(t.repeat) && std::isfinite(t.repeatDuration),
                             qPrintable(QStringLiteral("%1 %2 %3 %4 %5 %6").arg(t.begin).arg(t.duration).arg(t.accel).arg(t.decel).arg(t.repeat).arg(t.repeatDuration)));
                    ++seen;
                }
            }
        }
        QVERIFY(seen > 0);
        // Keyframes at a time that is not a number are not kept.
        const QString key = animXml("<p:anim calcmode='lin' valueType='num'><p:cBhvr><p:cTn id='%1' dur='500' fill='hold'/>%2<p:attrNameLst><p:attrName>ppt_x</p:attrName></p:attrNameLst></p:cBhvr>"
                                    "<p:tavLst><p:tav tm='nan'><p:val><p:fltVal val='inf'/></p:val></p:tav><p:tav tm='50000'><p:val><p:fltVal val='1'/></p:val></p:tav></p:tavLst></p:anim>")
                                .arg(animId()).arg(animTarget(4));
        const deck::Timeline withKeys = deck::readTimeline(animTiming(animStep({animGroup(0, {animNode("emph", 1, 0, "clickEffect", 0, {key})})})));
        int keys = 0;
        for (const deck::Step &step : withKeys.steps)
            for (const deck::Effect &e : step.effects)
                for (const deck::Behavior &b : e.behaviors)
                    for (const deck::Keyframe &k : b.keys) {
                        QVERIFY(std::isfinite(k.at));
                        ++keys;
                    }
        QVERIFY(keys >= 1);
    }

    // The steps of a slide's timing, their effects, and the behaviors of each,
    // with their times: a click starts a step, an effect that goes with the
    // one before starts with it (its delay on top), and one after starts when
    // the group before ends.
    void animationReadsClickSteps()
    {
        const deck::Timeline tl = deck::readTimeline(animTiming(
            animStep({animGroup(0, {animFadeIn(4, 500)})}) +
            animStep({animGroup(0, {animFlyIn(4, 400), animFadeIn(5, 300, "withEffect", 200)}), animGroup(700, {animFadeOut(6, 500, "afterEffect", 100)})})));
        QCOMPARE(int(tl.steps.size()), 2);
        QVERIFY(!tl.steps[0].automatic);
        QCOMPARE(int(tl.steps[0].effects.size()), 1);
        const deck::Effect &fade = tl.steps[0].effects[0];
        QVERIFY(fade.cls == deck::EffectClass::Entrance);
        QVERIFY(fade.start == deck::EffectStart::OnClick);
        QCOMPARE(fade.presetId, 10);
        QCOMPARE(fade.begin, 0.0);
        QCOMPARE(int(fade.behaviors.size()), 2);
        QVERIFY(fade.behaviors[0].kind == deck::Behavior::Kind::Set);
        QCOMPARE(fade.behaviors[0].attribute, QStringLiteral("style.visibility"));
        QCOMPARE(fade.behaviors[0].to, QStringLiteral("visible"));
        QCOMPARE(fade.behaviors[0].target.shape, 4);
        QVERIFY(fade.behaviors[0].timing.hold);
        QVERIFY(fade.behaviors[1].kind == deck::Behavior::Kind::Effect);
        QCOMPARE(fade.behaviors[1].filter, QStringLiteral("fade"));
        QVERIFY(fade.behaviors[1].entering);
        QCOMPARE(fade.behaviors[1].timing.duration, 500.0);
        QCOMPARE(fade.end(), 500.0);
        QCOMPARE(tl.steps[0].duration(), 500.0);
        QVERIFY(tl.steps[0].visual());
        // The second click: a fly in, a fade with it 200 ms later, and an exit after both, 100 ms after the group's start.
        const deck::Step &second = tl.steps[1];
        QCOMPARE(int(second.effects.size()), 3);
        QVERIFY(second.effects[0].start == deck::EffectStart::OnClick);
        QVERIFY(second.effects[1].start == deck::EffectStart::WithPrevious);
        QCOMPARE(second.effects[1].begin, 200.0);
        QVERIFY(second.effects[2].start == deck::EffectStart::AfterPrevious);
        QVERIFY(second.effects[2].cls == deck::EffectClass::Exit);
        QCOMPARE(second.effects[2].begin, 800.0);
        QCOMPARE(second.effects[2].end(), 1300.0);
        QCOMPARE(second.duration(), 1300.0);
        // The fly in is a set and a p:anim for x and for y; x runs from a formula to a formula.
        QCOMPARE(int(second.effects[0].behaviors.size()), 3);
        const deck::Behavior &x = second.effects[0].behaviors[1];
        QVERIFY(x.kind == deck::Behavior::Kind::Animate);
        QCOMPARE(x.attribute, QStringLiteral("ppt_x"));
        QCOMPARE(int(x.keys.size()), 2);
        QCOMPARE(x.keys[0].at, 0.0);
        QCOMPARE(x.keys[0].value, QStringLiteral("0-#ppt_w/2"));
        QCOMPARE(x.keys[1].at, 1.0);
        QCOMPARE(x.keys[1].value, QStringLiteral("#ppt_x"));
        QVERIFY(x.timing.hold);
        // A step that starts when the slide is shown says so; a slide without timing, or with a broken one, has no steps.
        QVERIFY(deck::readTimeline(animTiming(animStep({animGroup(0, {animAppear(4, "afterEffect")})}, true))).steps[0].automatic);
        // Even when the file leaves out the main sequence's start, if the first effect goes with or after one before it.
        QVERIFY(deck::readTimeline(animTiming(animStep({animGroup(0, {animAppear(4, "withEffect")})}))).steps[0].automatic);
        QVERIFY(!deck::readTimeline(animTiming(animStep({animGroup(0, {animAppear(4)})}))).steps[0].automatic);
        QVERIFY(!deck::readTimeline(animTiming(animSteps({animAppear(4), animAppear(5, "withEffect")}))).steps[1].automatic);
        QVERIFY(deck::readTimeline(QString()).isEmpty());
        QVERIFY(deck::readTimeline(QStringLiteral("<p:timing")).isEmpty());
        Page none;
        QVERIFY(deck::timelineOf(none).isEmpty());
        none.props[QStringLiteral("timingXml")] = animTiming(animSteps({animAppear(4)}));
        QCOMPARE(int(deck::timelineOf(none).steps.size()), 1);
    }

    // An entrance starts hidden; at its click it is shown and fades in with
    // the time, and played it stays.
    void animationFadeStates()
    {
        const deck::Timeline tl = deck::readTimeline(animTiming(animSteps({animFadeIn(4, 500)})));
        const deck::Geometry g = animGeometry();
        QVERIFY(!deck::statesAt(tl, g, 0).value(deck::Target{4}).visible);
        auto at = [&](double ms) { return deck::statesAt(tl, g, 0, ms).value(deck::Target{4}); };
        QVERIFY(at(0).visible);
        QCOMPARE(at(0).opacity, 0.0);
        QVERIFY(animNear(at(125).opacity, 0.25));
        QVERIFY(animNear(at(250).opacity, 0.5));
        QCOMPARE(at(500).opacity, 1.0);
        QCOMPARE(at(90000).opacity, 1.0);
        const deck::TargetState done = deck::statesAt(tl, g, 1).value(deck::Target{4});
        QVERIFY(done.visible);
        QCOMPARE(done.opacity, 1.0);
        QCOMPARE(done.offset, QPointF());
        QCOMPARE(done.scaleX, 1.0);
        QVERIFY(done.clip.isNull());
        QVERIFY(!deck::statesAt(tl, g, 0).contains(deck::Target{5}));
    }

    // Fly in from the left: x runs from -#ppt_w/2 (all of it off the slide) to
    // #ppt_x, so the shape is moved by the difference.
    void animationFlyInMoves()
    {
        const deck::Timeline tl = deck::readTimeline(animTiming(animSteps({animFlyIn(4, 500)})));
        const deck::Geometry g = animGeometry();
        auto at = [&](double ms) { return deck::statesAt(tl, g, 0, ms).value(deck::Target{4}); };
        // The middle starts at -100 points (half the width off the edge), 300 left of where it is.
        QVERIFY(animNear(at(0).offset.x(), -300));
        QVERIFY(animNear(at(250).offset.x(), -150));
        QVERIFY(animNear(at(500).offset.x(), 0));
        QCOMPARE(at(0).offset.y(), 0.0);
        QVERIFY(animNear(at(250).offset.y(), 0));
        QVERIFY(at(0).visible);
        QVERIFY(animNear(deck::statesAt(tl, g, 1).value(deck::Target{4}).offset.x(), 0));
    }

    // Effects with the one before and after it keep their own times, an exit
    // starts shown and ends hidden.
    void animationWithAndAfterPreviousAndExit()
    {
        const deck::Timeline tl = deck::readTimeline(animTiming(animStep(
            {animGroup(0, {animFlyIn(4, 400), animFadeIn(5, 300, "withEffect", 200)}), animGroup(700, {animFadeOut(6, 500, "afterEffect", 100)})})));
        const deck::Geometry g = animGeometry();
        auto at = [&](int shape, double ms) { return deck::statesAt(tl, g, 0, ms).value(deck::Target{shape}); };
        QVERIFY(deck::statesAt(tl, g, 0).value(deck::Target{6}).visible);   // an exit's target is there at first
        QVERIFY(!deck::statesAt(tl, g, 0).value(deck::Target{5}).visible);
        QVERIFY(at(4, 100).visible);
        QVERIFY(!at(5, 100).visible);                    // it waits 200 ms
        QVERIFY(at(5, 200).visible);
        QCOMPARE(at(5, 200).opacity, 0.0);
        QVERIFY(animNear(at(5, 350).opacity, 0.5));
        QVERIFY(at(6, 799).visible);
        QCOMPARE(at(6, 799).opacity, 1.0);               // the group at 700 and the effect's 100 ms: it starts at 800
        QVERIFY(animNear(at(6, 1050).opacity, 0.5));
        QVERIFY(at(6, 1298).visible);
        QVERIFY(!at(6, 1299).visible);                   // hidden when the fade is done
        const deck::States end = deck::statesAt(tl, g, 1);
        QVERIFY(end.value(deck::Target{4}).visible);
        QVERIFY(end.value(deck::Target{5}).visible);
        QCOMPARE(end.value(deck::Target{5}).opacity, 1.0);
        QVERIFY(!end.value(deck::Target{6}).visible);
        // An exit that comes after an entrance of the same shape: hidden, shown, then hidden.
        const deck::Timeline both = deck::readTimeline(animTiming(animSteps({animFadeIn(4, 100), animFadeOut(4, 100)})));
        QVERIFY(!deck::statesAt(both, g, 0).value(deck::Target{4}).visible);
        QVERIFY(deck::statesAt(both, g, 1).value(deck::Target{4}).visible);
        QVERIFY(!deck::statesAt(both, g, 2).value(deck::Target{4}).visible);
    }

    // A spin turns the shape about its middle, by the angle the file gives in
    // 60,000ths of a degree, and keeps the turn; a scale grows it about the middle.
    void animationSpinRotatesAndGrowScales()
    {
        const deck::Timeline tl = deck::readTimeline(animTiming(animSteps({animSpin(4, 2000, 360)})));
        const deck::Geometry g = animGeometry();
        QVERIFY(deck::statesAt(tl, g, 0).value(deck::Target{4}).visible);   // an emphasis starts in place
        QVERIFY(animNear(deck::statesAt(tl, g, 0, 0).value(deck::Target{4}).rotation, 0));
        QVERIFY(animNear(deck::statesAt(tl, g, 0, 500).value(deck::Target{4}).rotation, 90));
        QVERIFY(animNear(deck::statesAt(tl, g, 0, 1500).value(deck::Target{4}).rotation, 270));
        QVERIFY(animNear(deck::statesAt(tl, g, 1).value(deck::Target{4}).rotation, 360));
        const deck::Timeline grow = deck::readTimeline(animTiming(animSteps({animGrow(4, 1000, 150)})));
        QVERIFY(animNear(deck::statesAt(grow, g, 0, 500).value(deck::Target{4}).scaleX, 1.25));
        QVERIFY(animNear(deck::statesAt(grow, g, 0, 500).value(deck::Target{4}).scaleY, 1.25));
        QVERIFY(animNear(deck::statesAt(grow, g, 1).value(deck::Target{4}).scaleX, 1.5));
    }

    // A motion path is in fractions of the slide from where the shape is, and
    // the shape moves along it at an even speed.
    void animationMotionPath()
    {
        const deck::Geometry g = animGeometry();
        const deck::Timeline line = deck::readTimeline(animTiming(animSteps({animPath(4, 2000, "M 0 0 L 0.25 0.1 E")})));
        auto at = [&](const deck::Timeline &tl, double ms) { return deck::statesAt(tl, g, 0, ms).value(deck::Target{4}).offset; };
        QVERIFY(animNear(at(line, 1000).x(), 120));   // 0.125 of 960
        QVERIFY(animNear(at(line, 1000).y(), 27));    // 0.05 of 540
        QVERIFY(animNear(deck::statesAt(line, g, 1).value(deck::Target{4}).offset.x(), 240));
        QVERIFY(animNear(deck::statesAt(line, g, 1).value(deck::Target{4}).offset.y(), 54));
        QVERIFY(deck::statesAt(line, g, 0).value(deck::Target{4}).visible);
        const deck::Behavior &motion = line.steps[0].effects[0].behaviors[0];
        QVERIFY(motion.kind == deck::Behavior::Kind::Motion);
        QCOMPARE(motion.origin, QStringLiteral("layout"));
        QCOMPARE(motion.pathEditMode, QStringLiteral("relative"));
        QCOMPARE(motion.path.elementCount(), 2);
        // Along two lines, 96 and 108 points long: halfway is 6 points into the second.
        const deck::Timeline bend = deck::readTimeline(animTiming(animSteps({animPath(4, 2000, "M 0 0 L 0.1 0 L 0.1 0.2 E")})));
        QVERIFY(animNear(at(bend, 1000).x(), 96));
        QVERIFY(animNear(at(bend, 1000).y(), 6));
        // A curve: the path ends where it is told to.
        const deck::Timeline curve = deck::readTimeline(animTiming(animSteps({animPath(4, 2000, "M 0 0 C 0.1 0 0.2 0.1 0.25 0.1 E")})));
        QVERIFY(animNear(deck::statesAt(curve, g, 1).value(deck::Target{4}).offset.x(), 240));
        QVERIFY(at(curve, 1000).x() > 0 && at(curve, 1000).x() < 240);
    }

    // A build by paragraph aims each effect at a range of the text box's
    // paragraphs: they start hidden and come one click at a time, and the box
    // itself, which no effect aims at, is not in the states.
    void animationBuildsByParagraph()
    {
        const deck::Timeline tl = deck::readTimeline(animTiming(animSteps({animFadeIn(3, 300, "clickEffect", 0, 0), animFadeIn(3, 300, "clickEffect", 0, 1), animAppear(5)})));
        QCOMPARE(int(tl.steps.size()), 3);
        const deck::Target first{3, 0, 0}, second{3, 1, 1}, whole{3, -1, -1};
        QVERIFY(tl.steps[1].effects[0].behaviors[0].target == second);
        QVERIFY(second.paragraphs() && !whole.paragraphs());
        const deck::Geometry g = animGeometry();
        const deck::States start = deck::statesAt(tl, g, 0);
        QVERIFY(!start.value(first).visible);
        QVERIFY(!start.value(second).visible);
        QVERIFY(!start.contains(whole));
        const deck::States one = deck::statesAt(tl, g, 1);
        QVERIFY(one.value(first).visible);
        QVERIFY(!one.value(second).visible);
        const deck::States halfway = deck::statesAt(tl, g, 1, 150);
        QVERIFY(halfway.value(second).visible);
        QVERIFY(animNear(halfway.value(second).opacity, 0.5));
        QCOMPARE(halfway.value(first).opacity, 1.0);
        QVERIFY(deck::statesAt(tl, g, 3).value(deck::Target{5}).visible);
    }

    // The common effects uncover a shape with these filters; the part shown is a path over the unit square.
    void animationCommonMasksAreShapes()
    {
        auto at = [](const char *filter, double p, bool entering, double x, double y) {
            QPainterPath shown;
            return deck::effectMask(QString::fromLatin1(filter), p, entering, &shown) && shown.contains(QPointF(x, y));
        };
        QPainterPath none;
        QVERIFY(!deck::effectMask(QStringLiteral("fade"), 0.5, true, &none));
        QVERIFY(!deck::effectMask(QStringLiteral("wipe(left)"), 0.5, true, &none));
        // Blinds: each of the six slats is open for the first half of its height.
        QVERIFY(at("blinds(horizontal)", 0.5, true, 0.5, 0.02));
        QVERIFY(!at("blinds(horizontal)", 0.5, true, 0.5, 0.14));
        QVERIFY(at("blinds(horizontal)", 0.5, true, 0.5, 0.52));
        QVERIFY(at("blinds(vertical)", 0.5, true, 0.02, 0.5));
        QVERIFY(!at("blinds(vertical)", 0.5, true, 0.14, 0.5));
        // Checkerboard: one color of squares is in at half way, the other not yet; across fills each square from its left.
        QVERIFY(at("checkerboard(across)", 0.25, true, 0.03, 0.0625));   // first square, half filled
        QVERIFY(!at("checkerboard(across)", 0.25, true, 0.1, 0.0625));
        QVERIFY(!at("checkerboard(across)", 0.25, true, 0.19, 0.0625));    // the other color waits
        QVERIFY(at("checkerboard(across)", 0.5, true, 0.12, 0.0625));      // the first color is in
        QVERIFY(!at("checkerboard(across)", 0.5, true, 0.19, 0.0625));
        QVERIFY(at("checkerboard(down)", 0.25, true, 0.0625, 0.03));
        QVERIFY(!at("checkerboard(down)", 0.25, true, 0.0625, 0.1));
        // Random bars: more of them as it goes, all of them at the end, none at the start.
        auto area = [](const char *filter, double p) {
            QPainterPath shown;
            return deck::effectMask(QString::fromLatin1(filter), p, true, &shown) ? shown.simplified().boundingRect().width() * shown.simplified().boundingRect().height() : -1.0;
        };
        QCOMPARE(area("randombar(horizontal)", 0.0), 0.0);
        QVERIFY(area("randombar(horizontal)", 1.0) > 0.99);
        int slicesIn = 0;
        for (int i = 0; i < 20; ++i)
            if (at("randombar(horizontal)", 0.5, true, 0.5, (i + 0.5) / 20)) ++slicesIn;
        QVERIFY2(slicesIn > 3 && slicesIn < 17, qPrintable(QString::number(slicesIn)));
        int fewer = 0;
        for (int i = 0; i < 20; ++i)
            if (at("randombar(horizontal)", 0.25, true, 0.5, (i + 0.5) / 20) && !at("randombar(horizontal)", 0.75, true, 0.5, (i + 0.5) / 20)) ++fewer;
        QCOMPARE(fewer, 0);   // a bar that is in stays in
        // Box, circle, diamond, plus: out opens from the middle, in closes from the edges.
        for (const char *form : {"box", "circle", "diamond", "plus"}) {
            const QByteArray out = QByteArray(form) + "(out)", in = QByteArray(form) + "(in)";
            QVERIFY2(at(out, 0.5, true, 0.5, 0.5) && !at(out, 0.5, true, 0.02, 0.02), form);
            QVERIFY2(!at(in, 0.5, true, 0.5, 0.5) && at(in, 0.5, true, 0.02, 0.02), form);
            QVERIFY2(!at(out, 0.0, true, 0.5, 0.5) && !at(in, 0.0, true, 0.02, 0.02), form);
            QVERIFY2(at(out, 1.0, true, 0.02, 0.02) && at(in, 1.0, true, 0.5, 0.5), form);
            // An exit shows what an entrance has not.
            QVERIFY2(!at(out, 0.5, false, 0.5, 0.5) && at(out, 0.5, false, 0.02, 0.02), form);
        }
        QVERIFY(at("plus(out)", 0.2, true, 0.5, 0.1) && at("plus(out)", 0.2, true, 0.1, 0.5) && !at("plus(out)", 0.2, true, 0.1, 0.1));
        QVERIFY(at("diamond(out)", 0.25, true, 0.6, 0.55) && !at("diamond(out)", 0.25, true, 0.7, 0.7));
        QVERIFY(at("box(out)", 0.5, true, 0.7, 0.7) && !at("box(out)", 0.5, true, 0.8, 0.5));
        // Wheel: spokes sweep clockwise from the top.
        QVERIFY(at("wheel(1)", 0.5, true, 0.8, 0.5) && !at("wheel(1)", 0.5, true, 0.2, 0.5));   // the right half is in
        QVERIFY(at("wheel(4)", 0.5, true, 0.6, 0.3) && !at("wheel(4)", 0.5, true, 0.9, 0.4));   // half of each quarter
        QVERIFY(at("wheel(8)", 1.0, true, 0.1, 0.9) && at("wheel(8)", 1.0, true, 0.9, 0.1));
        // Dissolve: cells come in for good as it goes.
        int in25 = 0, in75 = 0, lost = 0;
        for (int j = 0; j < 20; ++j)
            for (int i = 0; i < 20; ++i) {
                const double x = (i + 0.5) / 20, y = (j + 0.5) / 20;
                const bool a = at("dissolve", 0.25, true, x, y), b = at("dissolve", 0.75, true, x, y);
                in25 += a;
                in75 += b;
                lost += a && !b;
            }
        QCOMPARE(lost, 0);
        QVERIFY2(in25 > 60 && in25 < 140 && in75 > 260 && in75 < 340, qPrintable(QStringLiteral("%1 %2").arg(in25).arg(in75)));
    }

    // Every effect of the common kinds, as the show plays it: nothing at its start, a part of the shape halfway, all of it at its end
    // (an entrance), and the other way round for an exit.
    void animationCommonEffectsPlayAsFrames()
    {
        auto d = editDeck();
        Page &slide = *d->pages[0];
        const deck::Geometry g = deck::geometryOf(*d, slide);
        const QStringList masked = {"blinds", "box", "checkerboard", "circle", "diamond", "plus", "dissolve", "randombars", "wheel"};
        const QStringList moved = {"peek", "stretch", "swivel", "expand", "spiral", "bounce"};
        int played = 0;
        for (const QString &id : masked + moved + QStringList{"flash"})
            for (const char *cls : {"entr.", "exit."}) {
                const deck::EffectKind *kind = deck::effectKind(QLatin1String(cls) + id);
                if (!kind) {
                    QVERIFY2(id == QLatin1String("flash") && cls == QLatin1String("exit."), qPrintable(QLatin1String(cls) + id));
                    continue;
                }
                const bool entering = kind->cls == deck::EffectClass::Entrance;
                for (const deck::EffectVariant &v : kind->variants) {
                    deck::AnimSequence seq;
                    deck::Anim a = deck::makeAnim(*kind, 3);
                    a.variant = v.key;
                    a.duration = 1000;
                    seq.add(a);
                    deck::setAnimations(*d, slide, seq);
                    const deck::Timeline tl = deck::readTimeline(slide.props.value(QStringLiteral("timingXml")).toString());
                    QVERIFY(!tl.isEmpty());
                    const QString where = kind->id + QLatin1Char(' ') + v.key;
                    const deck::Target t{3};
                    const deck::TargetState before = deck::statesAt(tl, g, 0).value(t), mid = deck::statesAt(tl, g, 0, 500).value(t), end = deck::statesAt(tl, g, 1).value(t);
                    if (id == QLatin1String("flash")) {
                        QVERIFY2(!before.visible, qPrintable(where));
                        QVERIFY2(mid.visible && !end.visible, qPrintable(where));   // it shows, and goes
                        ++played;
                        continue;
                    }
                    QVERIFY2(mid != before && mid != end, qPrintable(where + " halfway is the start or the end"));
                    if (masked.contains(id)) {
                        QVERIFY2(mid.masked && mid.visible, qPrintable(where));
                        QVERIFY2(!mid.mask.isEmpty() && !mid.mask.contains(QPointF(-1, -1)), qPrintable(where));
                    }
                    if (entering) {
                        QVERIFY2(end.visible && !end.masked && end.opacity == 1 && end.scaleX == 1 && end.scaleY == 1 && end.offset.isNull(), qPrintable(where + " does not end whole"));
                        QVERIFY2(!before.visible || before.masked || before.scaleX == 0 || before.scaleY == 0 || !before.offset.isNull(), qPrintable(where + " starts whole"));
                    } else {
                        QVERIFY2(!end.visible, qPrintable(where + " is still there"));
                    }
                    ++played;
                }
            }
        QVERIFY2(played >= 60, qPrintable(QString::number(played)));
    }

    // The mask a filter makes is what the timeline's state holds, halfway: the show, the gallery pictures, and the files all agree.
    void animationCommonEffectStateHoldsTheMask()
    {
        auto d = editDeck();
        Page &slide = *d->pages[0];
        const deck::Geometry g = deck::geometryOf(*d, slide);
        struct Case { const char *kind, *variant, *filter; bool entering; };
        for (const Case &c : {Case{"entr.blinds", "vertical", "blinds(vertical)", true}, Case{"entr.circle", "in", "circle(in)", true}, Case{"exit.checkerboard", "down", "checkerboard(down)", false},
                              Case{"entr.wheel", "s4", "wheel(4)", true}, Case{"exit.box", "out", "box(out)", false}, Case{"entr.peek", "bottom", "wipe(down)", true}}) {
            deck::AnimSequence seq;
            deck::Anim a = deck::makeAnim(QLatin1String(c.kind), 3);
            a.variant = QLatin1String(c.variant);
            a.duration = 1000;
            seq.add(a);
            deck::setAnimations(*d, slide, seq);
            QVERIFY2(slide.props.value(QStringLiteral("timingXml")).toString().contains(QLatin1String(c.filter)), c.filter);
            const deck::Timeline tl = deck::readTimeline(slide.props.value(QStringLiteral("timingXml")).toString());
            const deck::TargetState mid = deck::statesAt(tl, g, 0, 250).value(deck::Target{3});
            QPainterPath want;
            if (deck::effectMask(QLatin1String(c.filter), 0.25, c.entering, &want)) {
                QVERIFY2(mid.masked && mid.mask == want, c.filter);
            } else {
                QVERIFY2(!mid.masked && !mid.clip.isNull(), c.filter);   // a peek is a wipe's clip
            }
        }
    }

    // The common effects go through a saved file as they are: the preset numbers and ways (presetID, presetSubtype), the filter, and the
    // amount of a transparency, and read back as the same kinds and ways.
    void animationCommonEffectsSurviveAPptxFile()
    {
        auto d = editDeck();
        Page &slide = *d->pages[0];
        const QStringList ids = {"entr.blinds", "entr.box", "entr.checkerboard", "entr.circle", "entr.diamond", "entr.plus", "entr.dissolve", "entr.randombars", "entr.wheel",
                                 "entr.peek", "entr.flash", "entr.stretch", "entr.swivel", "entr.expand", "entr.spiral", "entr.bounce", "exit.blinds", "exit.box", "exit.checkerboard",
                                 "exit.circle", "exit.diamond", "exit.plus", "exit.dissolve", "exit.randombars", "exit.wheel", "exit.peek", "exit.stretch", "exit.swivel", "exit.expand",
                                 "exit.spiral", "exit.bounce", "emph.transparency"};
        deck::AnimSequence seq;
        QStringList wanted;
        for (const QString &id : ids) {
            const deck::EffectKind *kind = deck::effectKind(id);
            QVERIFY2(kind, qPrintable(id));
            for (const deck::EffectVariant &v : kind->variants) {
                deck::Anim a = deck::makeAnim(*kind, 3);
                a.variant = v.key;
                if (kind->amount == deck::EffectKind::Amount::Transparency) a.amount = 75;
                seq.add(a);
                wanted << id + QLatin1Char(' ') + v.key;
            }
        }
        deck::setAnimations(*d, slide, seq);
        const QString timing = slide.props.value(QStringLiteral("timingXml")).toString();
        for (const char *piece : {"presetID=\"3\"", "presetID=\"21\" presetClass=\"entr\" presetSubtype=\"8\"", "filter=\"blinds(horizontal)\"", "filter=\"checkerboard(down)\"", "filter=\"randombar(vertical)\"",
                                  "filter=\"box(out)\"", "filter=\"circle(in)\"", "filter=\"diamond(in)\"", "filter=\"plus(out)\"", "filter=\"wheel(8)\"", "filter=\"dissolve\"", "presetID=\"26\" presetClass=\"entr\"",
                                  "presetID=\"9\" presetClass=\"emph\"", "<p:strVal val=\"0.25\"/>"})
            QVERIFY2(timing.contains(QLatin1String(piece)), piece);
        QString err;
        const QByteArray bytes = deck::exportPresentation(*d, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        auto back = deck::importPresentation(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        const deck::AnimSequence again = deck::readAnimations(*back->pages[0]);
        QCOMPARE(int(again.effects.size()), int(wanted.size()));
        for (int i = 0; i < again.effects.size(); ++i) {
            const deck::Anim &b = again.effects[i];
            QVERIFY2(!b.custom() && b.kind + QLatin1Char(' ') + b.variant == wanted[i], qPrintable(wanted[i] + " came back as " + b.kind + " " + b.variant));
            if (b.kind == QLatin1String("emph.transparency")) QCOMPARE(b.amount, 75.0);
        }
    }

    // The masks are kept: the same filter, way, and progress (in 256ths) is built once; a few hundred of them at most are held.
    void animationMaskCacheKeepsWhatItBuilt()
    {
        deck::clearEffectMaskCache();
        QPainterPath first, second, near, other;
        QVERIFY(deck::effectMask(QStringLiteral("dissolve"), 0.5, true, &first));
        QCOMPARE(deck::effectMaskBuilds(), 1);
        QCOMPARE(deck::effectMaskCacheHits(), 0);
        QVERIFY(deck::effectMask(QStringLiteral("dissolve"), 0.5, true, &second));
        QCOMPARE(deck::effectMaskBuilds(), 1);   // not built again
        QCOMPARE(deck::effectMaskCacheHits(), 1);
        QCOMPARE(second, first);
        QVERIFY(deck::effectMask(QStringLiteral("dissolve"), 0.5 + 1.0 / 1000, true, &near));   // the same 256th
        QCOMPARE(deck::effectMaskBuilds(), 1);
        QCOMPARE(near, first);
        QVERIFY(deck::effectMask(QStringLiteral("dissolve"), 0.5, false, &other));   // an exit is another mask
        QVERIFY(deck::effectMask(QStringLiteral("dissolve"), 0.6, true, &other));
        QCOMPARE(deck::effectMaskBuilds(), 3);
        // A file's odd filters and every progress fill it to its limit and no further.
        for (int i = 0; i < 1000; ++i) {
            QPainterPath p;
            QVERIFY(deck::effectMask(QStringLiteral("blinds(h%1)").arg(i % 40), i / 1000.0, i % 2 == 0, &p));
        }
        QVERIFY2(deck::effectMaskCacheSize() > 0 && deck::effectMaskCacheSize() <= 128, qPrintable(QString::number(deck::effectMaskCacheSize())));
        // A name that is no filter is not kept, and a long one is refused before it is looked at.
        const int size = deck::effectMaskCacheSize();
        QPainterPath none;
        QVERIFY(!deck::effectMask(QStringLiteral("fade"), 0.5, true, &none));
        QVERIFY(!deck::effectMask(QStringLiteral("wheel(") + QString(5000, QLatin1Char('a')) + QLatin1Char(')'), 0.5, true, &none));
        QCOMPARE(deck::effectMaskCacheSize(), size);
    }

    // A slide of 200 dissolving shapes played for 60 frames builds each mask once per frame, not once per shape.
    void animationMasksAreBuiltOncePerFrame()
    {
        auto d = editDeck(200);
        Page &slide = *d->pages[0];
        deck::AnimSequence seq;
        for (int i = 0; i < 200; ++i) {
            deck::Anim a = deck::makeAnim(QStringLiteral("entr.dissolve"), 10 + i);
            a.duration = 1000;
            a.start = i == 0 ? deck::EffectStart::OnClick : deck::EffectStart::WithPrevious;
            seq.add(a);
        }
        deck::setAnimations(*d, slide, seq);
        const deck::Timeline tl = deck::readTimeline(slide.props.value(QStringLiteral("timingXml")).toString());
        const deck::Geometry g = deck::geometryOf(*d, slide);
        deck::clearEffectMaskCache();
        int masked = 0;
        for (int frame = 0; frame < 60; ++frame) {
            const deck::States states = deck::statesAt(tl, g, 0, frame * 1000.0 / 60);
            for (const deck::TargetState &s : states) masked += s.masked;
        }
        QVERIFY2(masked >= 200 * 59, qPrintable(QString::number(masked)));
        QVERIFY2(deck::effectMaskBuilds() <= 60, qPrintable(QString::number(deck::effectMaskBuilds())));
        QVERIFY2(deck::effectMaskCacheHits() >= 200 * 59 - 60, qPrintable(QString::number(deck::effectMaskCacheHits())));
    }

    // Painted through the show's own path, a checkerboard and a wheel halfway cover some of the shape and leave the rest as the slide has it.
    void animationMasksPaintInTheShow()
    {
        auto d = showDeck(1);
        Page &slide = *d->pages[0];
        numberShowShapes(slide);
        auto box = std::make_shared<ShapeItem>();
        box->rect = QRectF(600, 380, 120, 80);
        box->fill = Fill::solid(ColorRef::rgb(QColor(200, 60, 40)));
        box->sourceId = 7;
        slide.items.push_back(box);
        LayoutCache cache;
        const QColor fill(200, 60, 40), white(Qt::white);
        auto frame = [&](const char *kind, const char *variant, double ms) {
            deck::AnimSequence seq;
            deck::Anim a = deck::makeAnim(QLatin1String(kind), 7);
            a.variant = QLatin1String(variant);
            a.duration = 1000;
            seq.add(a);
            deck::setAnimations(*d, slide, seq);
            const deck::Timeline tl = deck::readTimeline(slide.props.value(QStringLiteral("timingXml")).toString());
            const deck::States states = deck::statesAt(tl, deck::geometryOf(*d, slide), 0, ms);
            return paintedSlide(d.get(), &cache, 0, [&](PaintContext &ctx) { deck::animate(ctx, *d, states); });
        };
        auto at = [&](const QImage &img, double x, double y) { return img.pixelColor(qRound(600 + x * 120), qRound(380 + y * 80)); };
        // Checkerboard across, half way: the squares of one color are in, the others not yet (a square is 15 by 10 points).
        QImage img = frame("entr.checkerboard", "across", 500);
        QCOMPARE(at(img, 0.5 / 8, 0.5 / 8), fill);
        QCOMPARE(at(img, 1.5 / 8, 0.5 / 8), white);
        QCOMPARE(at(img, 1.5 / 8, 1.5 / 8), fill);
        // Wheel of four, half way: half of each quarter, from the top, clockwise.
        img = frame("entr.wheel", "s4", 500);
        QCOMPARE(at(img, 0.6, 0.3), fill);
        QCOMPARE(at(img, 0.9, 0.4), white);
        // An exit shows what an entrance has not: the box opening out from the middle takes it away.
        img = frame("exit.box", "out", 500);
        QCOMPARE(at(img, 0.5, 0.5), white);
        QCOMPARE(at(img, 0.05, 0.05), fill);
        // At the end of an entrance all of it shows.
        img = frame("entr.wheel", "s4", 1000);
        QCOMPARE(at(img, 0.9, 0.4), fill);
        QCOMPARE(at(img, 0.05, 0.95), fill);
    }

    // Odd filters and sizes: a spoke count out of range is the nearest one, an unreadable way the first, a name with nothing in it no filter, and
    // an effect on a shape with no size or a very long one, or one that takes no time or forever, works a bounded amount and does not fall over.
    void animationHostileFiltersAreBounded()
    {
        auto mask = [](const char *filter, double p = 0.5) {
            QPainterPath shown;
            return deck::effectMask(QString::fromLatin1(filter), p, true, &shown) ? shown : QPainterPath(QPointF(-5, -5));
        };
        QCOMPARE(mask("wheel(999)"), mask("wheel(8)"));
        QCOMPARE(mask("wheel(0)"), mask("wheel(1)"));
        QCOMPARE(mask("wheel(x)"), mask("wheel(1)"));
        QCOMPARE(mask("blinds(x)"), mask("blinds(horizontal)"));
        QCOMPARE(mask("checkerboard(x)"), mask("checkerboard(across)"));
        QCOMPARE(mask("randombar(x)"), mask("randombar(horizontal)"));
        for (const char *none : {"checkerboard()", "wheel()", "wheel(-1)", "blinds(a b)", "box", "dissolve()", ""})
            QCOMPARE(mask(none), QPainterPath(QPointF(-5, -5)));
        for (const char *filter : {"wheel(999)", "wheel(8)", "dissolve", "checkerboard(across)", "randombar(vertical)", "plus(in)", "circle(in)", "blinds(vertical)"})
            for (double p : {0.0, 0.3, 1.0, 7.0, -3.0}) QVERIFY2(mask(filter, p).elementCount() < 10000, filter);
        // As a file has one.
        const deck::Timeline wheel = deck::readTimeline(animTiming(animSteps({animNode("entr", 21, 4, "clickEffect", 0, {animShow(10, true), animFilter(10, "wheel(999)", true, 1000)})})));
        auto d = editDeck(3);
        Page &slide = *d->pages[0];
        const deck::Geometry g = deck::geometryOf(*d, slide);
        const deck::TargetState viaFile = deck::statesAt(wheel, g, 0, 500).value(deck::Target{10});
        QVERIFY(viaFile.masked);
        QCOMPARE(viaFile.mask, mask("wheel(8)"));
        // A shape with no size, a very long one, and a normal one; no time at all and about eleven days.
        static_cast<ShapeItem *>(slide.items[2].get())->rect = QRectF(100, 100, 0, 0);
        static_cast<ShapeItem *>(slide.items[3].get())->rect = QRectF(0, 100, 20000, 1);
        LayoutCache cache;
        int painted = 0;
        for (int duration : {0, 1, 1000000000})
            for (const char *kind : {"entr.dissolve", "entr.wheel", "exit.checkerboard", "entr.blinds", "exit.circle"}) {
                deck::AnimSequence seq;
                for (int shape : {10, 11, 12}) {
                    deck::Anim a = deck::makeAnim(QLatin1String(kind), shape);
                    a.duration = duration;
                    a.start = deck::EffectStart::WithPrevious;
                    seq.add(a);
                }
                deck::setAnimations(*d, slide, seq);
                const deck::Timeline tl = deck::readTimeline(slide.props.value(QStringLiteral("timingXml")).toString());
                QVERIFY(!tl.isEmpty());
                for (double ms : {0.0, 500.0, 1e6}) {
                    const deck::States states = deck::statesAt(tl, g, 0, ms);
                    for (const deck::TargetState &s : states) QVERIFY2(s.mask.elementCount() < 10000, kind);
                    const QImage img = paintedSlide(d.get(), &cache, 0, [&](PaintContext &ctx) { deck::animate(ctx, *d, states); });
                    QVERIFY(!img.isNull());
                    ++painted;
                }
            }
        QCOMPARE(painted, 3 * 5 * 3);
    }

    // A line has no width or no height, so there is nothing to uncover: it shows at the end of an entrance and goes at the end of an exit.
    void animationDegenerateShapesShowAndHideAtTheEnd()
    {
        auto d = editDeck(2);
        Page &slide = *d->pages[0];
        static_cast<ShapeItem *>(slide.items[2].get())->rect = QRectF(100, 400, 200, 0);   // a flat line
        static_cast<ShapeItem *>(slide.items[3].get())->rect = QRectF(400, 400, 0, 60);    // an upright one
        const deck::Geometry g = deck::geometryOf(*d, slide);
        for (int shape : {10, 11})
            for (const char *kind : {"entr.checkerboard", "entr.wheel", "entr.dissolve", "exit.circle", "exit.blinds"}) {
                deck::AnimSequence seq;
                deck::Anim a = deck::makeAnim(QLatin1String(kind), shape);
                a.duration = 1000;
                seq.add(a);
                deck::setAnimations(*d, slide, seq);
                const deck::Timeline tl = deck::readTimeline(slide.props.value(QStringLiteral("timingXml")).toString());
                const QString where = QLatin1String(kind) + QLatin1Char(' ') + QString::number(shape);
                const deck::TargetState mid = deck::statesAt(tl, g, 0, 500).value(deck::Target{shape}), end = deck::statesAt(tl, g, 1).value(deck::Target{shape});
                QVERIFY2(!mid.masked && !end.masked, qPrintable(where));   // no mask over a box with no area
                if (kind[1] == 'n') {
                    QVERIFY2(!mid.visible && end.visible, qPrintable(where));   // an entrance: there at the end
                } else {
                    QVERIFY2(mid.visible && !end.visible, qPrintable(where));   // an exit: gone at the end
                }
            }
    }

    // What the program has no kind for stays as the file wrote it through a saved file: a Swivel whose path was changed by hand, and Strips.
    void animationUnknownEffectsSurviveSaving()
    {
        auto d = editDeck(2);
        Page &slide = *d->pages[0];
        deck::AnimSequence one;
        one.add(deck::makeAnim(QStringLiteral("entr.swivel"), 11));
        deck::setAnimations(*d, slide, one);
        QString swivel = slide.props.value(QStringLiteral("timingXml")).toString();
        QVERIFY(swivel.contains(QStringLiteral("#ppt_w*0.4")));
        QVERIFY(!deck::readAnimations(slide).effects[0].custom());   // as the program writes it, it is a kind
        swivel.replace(QStringLiteral("#ppt_w*0.4"), QStringLiteral("#ppt_w*0.45"));
        slide.props[QStringLiteral("timingXml")] = swivel;
        deck::AnimSequence seq = deck::readAnimations(slide);
        QCOMPARE(seq.effects.size(), 1);
        QVERIFY(seq.effects[0].custom());
        const QString strips = animNode("entr", 18, 1, "clickEffect", 0, {animShow(10, true), animFilter(10, "strips(rightDown)", true, 2000)});
        slide.props[QStringLiteral("timingXml")] = animTiming(animStep({animGroup(0, {strips})}));
        const deck::AnimSequence stripped = deck::readAnimations(slide);
        QCOMPARE(stripped.effects.size(), 1);
        QVERIFY(stripped.effects[0].custom());
        seq.effects.push_front(stripped.effects[0]);
        deck::setAnimations(*d, slide, seq);
        const deck::AnimSequence before = deck::readAnimations(slide);
        QCOMPARE(before.effects.size(), 2);
        QVERIFY(before.effects[0].custom() && before.effects[1].custom());
        QVERIFY(before.effects[0].xml.contains(QStringLiteral("strips(rightDown)")));
        QVERIFY(before.effects[1].xml.contains(QStringLiteral("#ppt_w*0.45")));
        QString err;
        const QByteArray bytes = deck::exportPresentation(*d, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        auto back = deck::importPresentation(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        const deck::AnimSequence after = deck::readAnimations(*back->pages[0]);
        QCOMPARE(after.effects.size(), 2);
        for (int i = 0; i < 2; ++i) {
            QVERIFY(after.effects[i].custom());
            QCOMPARE(after.effects[i].xml, before.effects[i].xml);   // byte for byte
        }
    }

    // A transparency is read as the effect it is whether the file animates the opacity or sets it, and both play.
    void animationTransparencyReadsBothForms()
    {
        auto d = editDeck(1);
        Page &slide = *d->pages[0];
        deck::AnimSequence seq;
        deck::Anim a = deck::makeAnim(QStringLiteral("emph.transparency"), 10);
        a.amount = 75;
        seq.add(a);
        deck::setAnimations(*d, slide, seq);
        const QString animated = slide.props.value(QStringLiteral("timingXml")).toString();
        QVERIFY(animated.contains(QStringLiteral("<p:anim ")));
        deck::AnimSequence read = deck::readAnimations(slide);
        QVERIFY(!read.effects[0].custom());
        QCOMPARE(read.effects[0].amount, 75.0);
        static const QRegularExpression form(QStringLiteral("<p:anim calcmode=\"lin\" valueType=\"num\">(<p:cBhvr>.*?</p:cBhvr>)<p:tavLst>.*?<p:tav tm=\"100000\"><p:val><p:strVal val=\"([^\"]*)\"/></p:val></p:tav></p:tavLst></p:anim>"),
                                             QRegularExpression::DotMatchesEverythingOption);
        QString set = animated;
        set.replace(form, QStringLiteral("<p:set>\\1<p:to><p:strVal val=\"\\2\"/></p:to></p:set>"));
        QVERIFY(set != animated && !set.contains(QStringLiteral("<p:anim ")));
        slide.props[QStringLiteral("timingXml")] = set;
        read = deck::readAnimations(slide);
        QCOMPARE(read.effects.size(), 1);
        QVERIFY2(!read.effects[0].custom(), "a set of the opacity is a Transparency too");
        QCOMPARE(read.effects[0].kind, QStringLiteral("emph.transparency"));
        QCOMPARE(read.effects[0].amount, 75.0);
        // And the shape is as clear as it says once it has played.
        const deck::Timeline tl = deck::readTimeline(set);
        QCOMPARE(deck::statesAt(tl, deck::geometryOf(*d, slide), 1).value(deck::Target{10}).opacity, 0.25);
    }

    // The Animations gallery lists each new effect (by the actions the command search and the ribbon use), with a picture that is not the
    // plain slide: halfway, the shape is cut or moved.
    void animationGalleryListsTheCommonEffects()
    {
        DeckWindow w;
        w.show();
        QTRY_VERIFY(w.windowHandle() && w.windowHandle()->isExposed());
        auto *gallery = w.ribbon()->findChild<Gallery *>(QStringLiteral("animationGallery"));
        QVERIFY(gallery);
        QSet<QString> ids;
        for (const GalleryItem &item : gallery->items()) ids.insert(item.id);
        Editor *ed = w.editor();
        Page &slide = *ed->doc()->pages[0];
        ed->select(slide.items[0]->id);
        const QStringList entrance = {"blinds", "box", "checkerboard", "circle", "diamond", "plus", "dissolve", "randombars", "wheel", "peek", "flash", "stretch", "swivel", "expand", "spiral", "bounce"};
        for (const QString &k : entrance) {
            QVERIFY2(ids.contains(QStringLiteral("entr.") + k), qPrintable(k));
            QVERIFY2(w.act(QStringLiteral("anim.set.entr.") + k), qPrintable(k));
            w.act(QStringLiteral("anim.set.entr.") + k)->trigger();   // and the effect is on the shape
            QVERIFY2(deck::readAnimations(slide).effects.size() == 1 && deck::readAnimations(slide).effects[0].kind == QStringLiteral("entr.") + k, qPrintable(k));
            if (k != QLatin1String("flash")) {
                QVERIFY2(ids.contains(QStringLiteral("exit.") + k), qPrintable(k));
                QVERIFY2(w.act(QStringLiteral("anim.set.exit.") + k), qPrintable(k));
                w.act(QStringLiteral("anim.set.exit.") + k)->trigger();
                QVERIFY2(deck::readAnimations(slide).effects.size() == 1 && deck::readAnimations(slide).effects[0].kind == QStringLiteral("exit.") + k, qPrintable(k));
            }
        }
        QVERIFY(ids.contains(QStringLiteral("emph.transparency")));
        // A picture of a masked effect differs from the same shape unmasked.
        const QSize size(64, 60);
        const QImage checker = effectIcon(*deck::effectKind(QStringLiteral("entr.checkerboard"))).pixmap(size).toImage(), circle = effectIcon(*deck::effectKind(QStringLiteral("entr.circle"))).pixmap(size).toImage(),
                     appear = effectIcon(*deck::effectKind(QStringLiteral("entr.appear"))).pixmap(size).toImage();
        QVERIFY(checker != appear && circle != appear && checker != circle);
        // The effect's options: the wheel's spokes and the transparency's amount.
        deck::Anim wheel = deck::makeAnim(QStringLiteral("entr.wheel"), 3);
        AnimationOptionsDialog dlg(wheel, false, AnimationOptionsDialog::EffectTab);
        auto *variant = dlg.findChild<QComboBox *>(QStringLiteral("animVariant"));
        QVERIFY(variant);
        QCOMPARE(variant->count(), 5);
        deck::Anim clear = deck::makeAnim(QStringLiteral("emph.transparency"), 3);
        QCOMPARE(clear.amount, 50.0);
        AnimationOptionsDialog dlg2(clear, false, AnimationOptionsDialog::EffectTab);
        auto *amount = dlg2.findChild<QDoubleSpinBox *>(QStringLiteral("animAmount"));
        QVERIFY(amount);
        amount->setValue(25);
        QCOMPARE(dlg2.result().amount, 25.0);
    }

    // The mid-way pictures of the new effects, when JO_SHOT_DIR names a folder: the gallery and two effects in the show.
    void animationCommonEffectScreenshots()
    {
        const QString folder = qEnvironmentVariable("JO_SHOT_DIR");
        if (folder.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        QTRY_VERIFY(w.windowHandle() && w.windowHandle()->isExposed());
        Editor *ed = w.editor();
        w.newSlide(QStringLiteral("obj"));
        auto onSlide = std::make_shared<ShapeItem>();
        onSlide->rect = QRectF(560, 330, 300, 150);
        onSlide->fill = Fill::solid(ColorRef::rgb(QColor(0x3A, 0x6E, 0xA5)));
        ed->doc()->pages[ed->currentPage()]->items.push_back(onSlide);
        ed->select(onSlide->id);
        w.ribbon()->showTab(w.ribbon()->tab(QStringLiteral("Animations")));
        auto *gallery = w.ribbon()->findChild<Gallery *>(QStringLiteral("animationGallery"));
        QVERIFY(gallery);
        QApplication::processEvents();
        for (QToolButton *b : gallery->findChildren<QToolButton *>())
            if (b->accessibleName() == QLatin1String("Show all")) b->click();
        QTRY_VERIFY(QApplication::activePopupWidget());
        QVERIFY(QApplication::activePopupWidget()->grab().toImage().save(QDir(folder).filePath(QStringLiteral("common-effects-gallery.png"))));
        QApplication::activePopupWidget()->close();
        // Two effects, mid-way: a checkerboard and a wheel, each on a colored shape of a slide.
        auto d = editDeck(2);
        Page &slide = *d->pages[0];
        for (int i : {0, 1}) {
            auto *box = static_cast<ShapeItem *>(slide.items[slide.items.size() - 2 + i].get());
            box->rect = QRectF(200 + 360 * i, 200, 300, 200);
            box->fill = Fill::solid(ColorRef::rgb(QColor(0x3A, 0x6E, 0xA5)));
        }
        deck::AnimSequence seq;
        seq.add(deck::makeAnim(QStringLiteral("entr.checkerboard"), 10));
        deck::Anim wheel = deck::makeAnim(QStringLiteral("entr.wheel"), 11);
        wheel.variant = QStringLiteral("s4");
        wheel.start = deck::EffectStart::WithPrevious;
        seq.add(wheel);
        deck::setAnimations(*d, slide, seq);
        const deck::Timeline tl = deck::playableTimeline(*d, slide);
        QCOMPARE(int(tl.steps.size()), 1);
        const deck::States states = deck::statesAt(tl, deck::geometryOf(*d, slide), 0, 250);
        LayoutCache cache;
        const QImage frame = renderSlideImage(d.get(), &cache, 0, QSize(960, 540), 1, Qt::black, &states);
        QVERIFY(!frame.isNull());
        QVERIFY(frame.save(QDir(folder).filePath(QStringLiteral("common-effects-midway.png"))));
        // The same two at another moment, so the pictures show the move.
        const deck::States later = deck::statesAt(tl, deck::geometryOf(*d, slide), 0, 400);
        QVERIFY(renderSlideImage(d.get(), &cache, 0, QSize(960, 540), 1, Qt::black, &later).save(QDir(folder).filePath(QStringLiteral("common-effects-midway2.png"))));
    }

    // A wipe is a clip of the shape: the part shown, as shares of its size.
    void animationWipeClips()
    {
        const deck::Geometry g = animGeometry();
        auto clipOf = [&](const char *direction, bool entering) {
            const deck::Timeline tl = deck::readTimeline(animTiming(animSteps({animWipe(4, direction, entering, 1000)})));
            return deck::statesAt(tl, g, 0, 500).value(deck::Target{4}).clip;
        };
        QCOMPARE(clipOf("wipe(left)", true), QRectF(0, 0, 0.5, 1));      // from the left edge
        QCOMPARE(clipOf("wipe(right)", true), QRectF(0.5, 0, 0.5, 1));
        QCOMPARE(clipOf("wipe(up)", true), QRectF(0, 0, 1, 0.5));        // from the top
        QCOMPARE(clipOf("wipe(down)", true), QRectF(0, 0.5, 1, 0.5));    // from the bottom
        // Going out, the part left is the part the wipe has not reached.
        QCOMPARE(clipOf("wipe(left)", false), QRectF(0.5, 0, 0.5, 1));
        QCOMPARE(clipOf("wipe(down)", false), QRectF(0, 0, 1, 0.5));
        // At the start nothing is shown, but the clip is there; at the end there is none.
        const deck::Timeline tl = deck::readTimeline(animTiming(animSteps({animWipe(4, "wipe(left)", true, 1000)})));
        QVERIFY(!deck::statesAt(tl, g, 0, 0).value(deck::Target{4}).clip.isNull());
        QVERIFY(deck::statesAt(tl, g, 1).value(deck::Target{4}).clip.isNull());
        // Another filter is drawn as a fade.
        const deck::Timeline wheel = deck::readTimeline(animTiming(animSteps({animNode("entr", 18, 1, "clickEffect", 0, {animShow(4, true), animFilter(4, "strips(rightDown)", true, 1000)})})));
        const deck::TargetState w = deck::statesAt(wheel, g, 0, 250).value(deck::Target{4});
        QVERIFY(animNear(w.opacity, 0.25));
        QVERIFY(w.clip.isNull());
    }

    // A value a formula can't give leaves the shape where it is; the
    // formulas read numbers, #names, + - * /, and parentheses.
    void animationFormulasAndFallbacks()
    {
        const QHash<QString, double> v{{"ppt_x", 0.25}, {"ppt_y", 0.5}, {"ppt_w", 0.2}, {"ppt_h", 0.1}};
        bool ok = false;
        QVERIFY(animNear(deck::evaluateFormula(QStringLiteral("0-#ppt_w/2"), v, &ok), -0.1) && ok);
        QVERIFY(animNear(deck::evaluateFormula(QStringLiteral("1+#ppt_h/2"), v, &ok), 1.05) && ok);
        QVERIFY(animNear(deck::evaluateFormula(QStringLiteral("#ppt_x"), v, &ok), 0.25) && ok);
        QVERIFY(animNear(deck::evaluateFormula(QStringLiteral("(#ppt_x+#ppt_y)*2"), v, &ok), 1.5) && ok);
        QVERIFY(animNear(deck::evaluateFormula(QStringLiteral(" 1 + 2 * 3 "), v, &ok), 7) && ok);
        QVERIFY(animNear(deck::evaluateFormula(QStringLiteral("2*(3+4)/7"), v, &ok), 2) && ok);
        QVERIFY(animNear(deck::evaluateFormula(QStringLiteral("-#ppt_x"), v, &ok), -0.25) && ok);
        QVERIFY(animNear(deck::evaluateFormula(QStringLiteral("0.5"), v, &ok), 0.5) && ok);
        QVERIFY(animNear(deck::evaluateFormula(QStringLiteral("1-1-1"), v, &ok), -1) && ok);   // left to right
        for (const char *bad : {"", "#nope", "1 +", "(1", "abc", "1 2", "1/0", "#ppt_x)"}) {
            ok = true;
            QVERIFY2(std::isnan(deck::evaluateFormula(QString::fromLatin1(bad), v, &ok)), bad);
            QVERIFY2(!ok, bad);
        }
        // An animation whose start value can't be read starts from where the shape is.
        const deck::Geometry g = animGeometry();
        const deck::Timeline tl = deck::readTimeline(animTiming(animSteps({animNode("emph", 0, 0, "clickEffect", 0, {animValues(4, "ppt_x", "bogus(1)", "#ppt_x", 400)})})));
        QCOMPARE(deck::statesAt(tl, g, 0, 100).value(deck::Target{4}).offset, QPointF());
        QCOMPARE(deck::statesAt(tl, g, 1).value(deck::Target{4}).offset, QPointF());
    }

    // A behavior's time: its delay, how long a run is, speeding up and
    // slowing down, going back, repeating, and the end.
    void animationTimingEasesRepeatsAndReverses()
    {
        using Phase = deck::Timing::Phase;
        deck::Timing t;
        t.begin = 100;
        t.duration = 1000;
        double p = -1;
        QVERIFY(t.phaseAt(99, &p) == Phase::Before);
        QVERIFY(t.phaseAt(100, &p) == Phase::Running);
        QCOMPARE(p, 0.0);
        QVERIFY(t.phaseAt(600, &p) == Phase::Running);
        QVERIFY(animNear(p, 0.5));
        QVERIFY(t.phaseAt(1100, &p) == Phase::After);
        QCOMPARE(p, 1.0);
        QCOMPARE(t.end(), 1100.0);
        // Half a run speeding up and half slowing down: a quarter in, an eighth of the way.
        t.accel = 0.5;
        t.decel = 0.5;
        t.phaseAt(350, &p);
        QVERIFY(animNear(p, 0.125));
        t.phaseAt(850, &p);
        QVERIFY(animNear(p, 0.875));
        t.phaseAt(600, &p);
        QVERIFY(animNear(p, 0.5));
        // Going back after going: twice as long, and it ends where it began.
        t = deck::Timing();
        t.duration = 1000;
        t.autoReverse = true;
        QCOMPARE(t.activeDuration(), 2000.0);
        QVERIFY(t.phaseAt(1500, &p) == Phase::Running);
        QVERIFY(animNear(p, 0.5));
        QVERIFY(t.phaseAt(2000, &p) == Phase::After);
        QCOMPARE(p, 0.0);
        // Twice: the second run starts over, and it ends at the end.
        t = deck::Timing();
        t.duration = 1000;
        t.repeat = 2;
        QCOMPARE(t.activeDuration(), 2000.0);
        t.phaseAt(1500, &p);
        QVERIFY(animNear(p, 0.5));
        QVERIFY(t.phaseAt(2000, &p) == Phase::After);
        QCOMPARE(p, 1.0);
        // "Until the end" is played once; a cap on all the runs cuts them off.
        t.repeat = -1;
        QCOMPARE(t.activeDuration(), 1000.0);
        t.repeat = 10;
        t.repeatDuration = 2500;
        QCOMPARE(t.activeDuration(), 2500.0);
        QVERIFY(t.phaseAt(2500, &p) == Phase::After);
        QVERIFY(animNear(p, 0.5));
        // A duration that is indefinite counts as done where it begins.
        t = deck::Timing();
        t.begin = 40;
        QVERIFY(t.phaseAt(39, &p) == Phase::Before);
        QVERIFY(t.phaseAt(40, &p) == Phase::After);
        QCOMPARE(p, 1.0);
        QCOMPARE(t.activeDuration(), 0.0);
        // And all of it from a file: the cTn's accel, decel, autoRev, repeatCount and fill.
        const QString xml = animTiming(animSteps({animNode("emph", 0, 0, "clickEffect", 0, {
            animXml("<p:animRot by='3600000'><p:cBhvr><p:cTn id='9' dur='1000' accel='50000' decel='50000' autoRev='1' repeatCount='2000' fill='hold'><p:stCondLst><p:cond delay='250'/></p:stCondLst></p:cTn>") + animTarget(4) +
            QStringLiteral("</p:cBhvr></p:animRot>")})}));
        const deck::Timing read = deck::readTimeline(xml).steps[0].effects[0].behaviors[0].timing;
        QCOMPARE(read.begin, 250.0);
        QCOMPARE(read.duration, 1000.0);
        QCOMPARE(read.accel, 0.5);
        QCOMPARE(read.decel, 0.5);
        QVERIFY(read.autoReverse && read.hold);
        QCOMPARE(read.repeat, 2.0);
        QCOMPARE(read.activeDuration(), 4000.0);
    }

    // Media calls are read, not played: a step with only a media call shows
    // nothing and takes no click. Interactive sequences are read as triggers.
    void animationReadsMediaAndTriggers()
    {
        const QString trigger = animXml("<p:seq concurrent='1' nextAc='seek'><p:cTn id='40' restart='whenNotActive' fill='hold' evtFilter='cancelBubble' nodeType='interactiveSeq'><p:stCondLst><p:cond evt='onClick' delay='0'><p:tgtEl><p:spTgt spid='6'/></p:tgtEl></p:cond></p:stCondLst><p:endSync evt='end' delay='0'><p:rtn val='all'/></p:endSync><p:childTnLst>")
            + animGroup(0, {animFadeIn(5, 500)}) + animXml("</p:childTnLst></p:cTn><p:nextCondLst><p:cond evt='onClick' delay='0'><p:tgtEl><p:spTgt spid='6'/></p:tgtEl></p:cond></p:nextCondLst></p:seq>");
        const QString xml = animTiming(animSteps({animMediaCall(4)}), animXml("<p:video><p:cMediaNode vol='80000'><p:cTn id='30' fill='hold' display='0'><p:stCondLst><p:cond delay='indefinite'/></p:stCondLst></p:cTn><p:tgtEl><p:spTgt spid='4'/></p:tgtEl></p:cMediaNode></p:video>") + trigger);
        const deck::Timeline tl = deck::readTimeline(xml);
        QCOMPARE(int(tl.steps.size()), 1);
        QVERIFY(tl.steps[0].effects[0].cls == deck::EffectClass::Media);
        QVERIFY(tl.steps[0].effects[0].behaviors[0].kind == deck::Behavior::Kind::Command);
        QCOMPARE(tl.steps[0].effects[0].behaviors[0].command, QStringLiteral("playFrom(0.0)"));
        QVERIFY(!tl.steps[0].visual());
        QCOMPARE(int(tl.triggers.size()), 1);
        QCOMPARE(tl.triggers[0].shape, 6);
        QCOMPARE(int(tl.triggers[0].effects.size()), 1);
        // Read alone nothing starts hidden for a click (the animation pane draws it so); with the show's say-so what the interactive sequence brings in does, and the shape it waits for is not in the states.
        QVERIFY(deck::statesAt(tl, animGeometry(), 0).isEmpty());
        deck::Timeline armed = tl;
        deck::armTriggers(armed, {6});
        const deck::States before = deck::statesAt(armed, animGeometry(), 0);
        QCOMPARE(int(before.size()), 1);
        QVERIFY(!before.value(deck::Target{5, -1, -1}).visible);
        deck::armTriggers(armed, {});
        QVERIFY(deck::statesAt(armed, animGeometry(), 0).isEmpty());
        Page slide;
        slide.props[QStringLiteral("timingXml")] = xml;
        QVERIFY(deck::playableTimeline(slide).steps.isEmpty());
        slide.props[QStringLiteral("timingXml")] = animTiming(animSteps({animMediaCall(4), animAppear(5)}));
        QCOMPARE(int(deck::playableTimeline(slide).steps.size()), 1);
        QCOMPARE(int(deck::timelineOf(slide).steps.size()), 2);
    }

    // A container with hundreds of effects, and trigger after trigger, are cut where the limits say: the effects kept are counted (a trigger's 200, a slide's 1000 in all), not only
    // what is played.
    void hostileTimingKeepsToTheTriggerLimits()
    {
        QStringList many;
        for (int i = 0; i < 300; ++i) many << animAppear(5);
        const QString one = animGroup(0, many);
        QString after;
        for (int shape = 20; shape < 28; ++shape)
            after += animXml("<p:seq concurrent='1' nextAc='seek'><p:cTn id='%1' restart='whenNotActive' fill='hold' evtFilter='cancelBubble' nodeType='interactiveSeq'><p:stCondLst><p:cond evt='onClick' delay='0'><p:tgtEl><p:spTgt spid='%2'/></p:tgtEl></p:cond></p:stCondLst><p:endSync evt='end' delay='0'><p:rtn val='all'/></p:endSync><p:childTnLst>").arg(500 + shape).arg(shape)
                     + one + animXml("</p:childTnLst></p:cTn></p:seq>");
        const deck::Timeline tl = deck::readTimeline(animTiming(animSteps({}), after));
        int total = 0;
        for (const deck::Trigger &t : tl.triggers) {
            QVERIFY(t.effects.size() <= deck::kMaxTriggerEffects);
            total += int(t.effects.size());
        }
        QCOMPARE(total, deck::kMaxSlideTriggerEffects);
        QCOMPARE(int(tl.triggers.size()), deck::kMaxSlideTriggerEffects / deck::kMaxTriggerEffects);
        // A shape's sequences are one trigger, in the file's order, to the same limits.
        QString same;
        for (int i = 0; i < 300; ++i)
            same += animXml("<p:seq concurrent='1' nextAc='seek'><p:cTn id='%1' restart='whenNotActive' fill='hold' evtFilter='cancelBubble' nodeType='interactiveSeq'><p:stCondLst><p:cond evt='onClick' delay='0'><p:tgtEl><p:spTgt spid='7'/></p:tgtEl></p:cond></p:stCondLst><p:endSync evt='end' delay='0'><p:rtn val='all'/></p:endSync><p:childTnLst>").arg(700 + i)
                    + animGroup(0, {animAppear(1 + i)}) + animXml("</p:childTnLst></p:cTn></p:seq>");
        const deck::Timeline merged = deck::readTimeline(animTiming(animSteps({}), same));
        QCOMPARE(int(merged.triggers.size()), 1);
        QCOMPARE(int(merged.triggers[0].effects.size()), deck::kMaxTriggerEffects);
        QCOMPARE(merged.triggers[0].effects[0].behaviors[0].target.shape, 1);
        QCOMPARE(merged.triggers[0].effects[199].behaviors[0].target.shape, 200);
    }

    // Nodes nested deeper than the limit hold no effects: a file that nests them 10,000 deep is refused by the reader, and one that nests them past the limit but within the reader's own is read to the limit only.
    void hostileTimingNestingIsBounded()
    {
        auto nested = [&](int depth, bool trigger) {
            QString inner = animAppear(9);
            for (int i = 0; i < depth; ++i) inner = animXml("<p:par><p:cTn id='5' fill='hold'><p:childTnLst>") + inner + animXml("</p:childTnLst></p:cTn></p:par>");
            if (!trigger) return animTiming(animXml("<p:par><p:cTn id='3' fill='hold'><p:stCondLst><p:cond delay='indefinite'/></p:stCondLst><p:childTnLst>") + inner + animXml("</p:childTnLst></p:cTn></p:par>"));
            return animTriggerTiming(animSteps({}), {{4, inner}});
        };
        // (animTriggerTiming wraps the effect in one group; the nesting adds to it)
        for (const bool trigger : {false, true}) {
            const auto effects = [&](int depth) {
                const deck::Timeline tl = deck::readTimeline(nested(depth, trigger));
                return trigger ? (tl.triggers.isEmpty() ? 0 : int(tl.triggers[0].effects.size())) : (tl.steps.isEmpty() ? 0 : int(tl.steps[0].effects.size()));
            };
            QCOMPARE(effects(10), 1);
            QCOMPARE(effects(deck::kMaxTimingDepth + 4), 0);
            QCOMPARE(effects(10000), 0);
        }
    }

    // The effects of a timing as its tree lays them out: "<click> <part's delay> <how it starts> <shape> <preset>/<subtype>" each.
    static QStringList animOutline(const QString &timing)
    {
        QStringList out;
        QDomDocument dom;
        if (!office::parseXml(timing.toUtf8(), &dom)) return out;
        int clicks = 0;
        std::function<void(const QDomElement &, int, int)> walk = [&](const QDomElement &e, int click, int part) {
            for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) {
                if (c.localName() == QLatin1String("cTn")) {
                    const QString type = c.attribute(QStringLiteral("nodeType"));
                    if (type.endsWith(QLatin1String("Effect"))) {
                        QString spid;
                        QVector<QDomElement> stack{c};
                        while (!stack.isEmpty() && spid.isEmpty()) {
                            const QDomElement x = stack.takeLast();
                            if (x.localName() == QLatin1String("spTgt")) spid = x.attribute(QStringLiteral("spid"));
                            for (QDomElement k = x.firstChildElement(); !k.isNull(); k = k.nextSiblingElement()) stack << k;
                        }
                        out << QStringLiteral("%1 %2 %3 %4 %5/%6").arg(click).arg(part).arg(type, spid, c.attribute(QStringLiteral("presetID")), c.attribute(QStringLiteral("presetSubtype")));
                        continue;
                    }
                    const QDomElement cond = c.firstChildElement(QStringLiteral("stCondLst")).firstChildElement(QStringLiteral("cond"));
                    const QString delay = cond.attribute(QStringLiteral("delay"));
                    bool byItself = false;
                    for (QDomElement k = c.firstChildElement(QStringLiteral("stCondLst")).firstChildElement(); !k.isNull(); k = k.nextSiblingElement())
                        byItself |= k.attribute(QStringLiteral("evt")) == QLatin1String("onBegin");
                    if (delay == QLatin1String("indefinite")) walk(c.firstChildElement(QStringLiteral("childTnLst")), byItself ? 0 : ++clicks, 0);
                    else if (type.isEmpty()) walk(c.firstChildElement(QStringLiteral("childTnLst")), click, delay.toInt());
                    else walk(c.firstChildElement(QStringLiteral("childTnLst")), click, part);
                } else {
                    walk(c, click, part);
                }
            }
        };
        const QDomElement main = [&] {
            QVector<QDomElement> stack{dom.documentElement()};
            while (!stack.isEmpty()) {
                const QDomElement x = stack.takeLast();
                if (x.localName() == QLatin1String("cTn") && x.attribute(QStringLiteral("nodeType")) == QLatin1String("mainSeq")) return x;
                for (QDomElement k = x.firstChildElement(); !k.isNull(); k = k.nextSiblingElement()) stack << k;
            }
            return QDomElement();
        }();
        walk(main.firstChildElement(QStringLiteral("childTnLst")), 0, 0);
        return out;
    }

    // Each kind of effect, in each of its ways, is written so that it reads back as the same kind, way, and length: the
    // timing is exactly what the presentation program writes for it.
    void animationEditKindsRoundTrip()
    {
        const auto &kinds = deck::effectKinds();
        QVERIFY(kinds.size() > 20);
        QSet<QString> ids;
        QSet<deck::EffectClass> classes;
        for (const deck::EffectKind &kind : kinds) {
            QVERIFY2(!ids.contains(kind.id), qPrintable(kind.id));
            ids.insert(kind.id);
            classes.insert(kind.cls);
            QVERIFY(!kind.name.isEmpty() && !kind.variants.isEmpty());
        }
        QCOMPARE(int(classes.size()), 4);   // entrance, exit, emphasis, and motion path
        QVERIFY(deck::effectKind(QStringLiteral("entr.fade")) && deck::effectKind(QStringLiteral("exit.fly")) && deck::effectKind(QStringLiteral("emph.spin")) && deck::effectKind(QStringLiteral("path.lines")));
        auto d = editDeck();
        Page &slide = *d->pages[0];
        int made = 0;
        for (const deck::EffectKind &kind : kinds) {
            QSet<QString> keys;
            for (const deck::EffectVariant &v : kind.variants) {
                QVERIFY2(!keys.contains(v.key), qPrintable(kind.id + " " + v.key));
                keys.insert(v.key);
                deck::AnimSequence seq;
                deck::Anim a = deck::makeAnim(kind, 3);
                a.variant = v.key;
                seq.add(a);
                deck::setAnimations(*d, slide, seq);
                const QString where = kind.id + QLatin1Char(' ') + v.key;
                QVERIFY2(animIdProblem(slide.props.value(QStringLiteral("timingXml")).toString()).isEmpty(), qPrintable(where));
                QVERIFY2(!slide.props.value(QStringLiteral("timingXml")).toString().isEmpty(), qPrintable(where));
                const deck::AnimSequence back = deck::readAnimations(slide);
                QVERIFY2(back.effects.size() == 1, qPrintable(where));
                const deck::Anim &b = back.effects[0];
                QVERIFY2(!b.custom() && b.kind == kind.id && b.variant == v.key, qPrintable(where + " read as " + b.kind + " " + b.variant));
                QCOMPARE(b.duration, a.duration);
                QCOMPARE(b.shape, 3);
                QCOMPARE(b.smoothStart, a.smoothStart);
                QCOMPARE(b.amount, a.amount);
                ++made;
            }
        }
        QVERIFY(made > 100);   // the motion paths alone are 64
    }

    // The first effect of a title, as the presentation program writes it for a Fade on a click: the same XML, ids and all.
    void animationEditWritesAFadeAsTheProgramDoes()
    {
        auto d = editDeck();
        Page &slide = *d->pages[0];
        deck::AnimSequence seq;
        seq.add(deck::makeAnim(QStringLiteral("entr.fade"), 2));
        deck::setAnimations(*d, slide, seq);
        const QString expected = animXml(
            "<p:timing xmlns:p='http://schemas.openxmlformats.org/presentationml/2006/main'><p:tnLst><p:par><p:cTn id='1' dur='indefinite' restart='never' nodeType='tmRoot'><p:childTnLst>"
            "<p:seq concurrent='1' nextAc='seek'><p:cTn id='2' dur='indefinite' nodeType='mainSeq'><p:childTnLst>"
            "<p:par><p:cTn id='3' fill='hold'><p:stCondLst><p:cond delay='indefinite'/></p:stCondLst><p:childTnLst>"
            "<p:par><p:cTn id='4' fill='hold'><p:stCondLst><p:cond delay='0'/></p:stCondLst><p:childTnLst>"
            "<p:par><p:cTn id='5' presetID='10' presetClass='entr' presetSubtype='0' fill='hold' grpId='0' nodeType='clickEffect' nodePh='1'><p:stCondLst><p:cond delay='0'/></p:stCondLst><p:childTnLst>"
            "<p:set><p:cBhvr><p:cTn id='6' dur='1' fill='hold'><p:stCondLst><p:cond delay='0'/></p:stCondLst></p:cTn><p:tgtEl><p:spTgt spid='2'/></p:tgtEl><p:attrNameLst><p:attrName>style.visibility</p:attrName></p:attrNameLst></p:cBhvr><p:to><p:strVal val='visible'/></p:to></p:set>"
            "<p:animEffect transition='in' filter='fade'><p:cBhvr><p:cTn id='7' dur='500'/><p:tgtEl><p:spTgt spid='2'/></p:tgtEl></p:cBhvr></p:animEffect>"
            "</p:childTnLst></p:cTn></p:par></p:childTnLst></p:cTn></p:par></p:childTnLst></p:cTn></p:par></p:childTnLst></p:cTn>"
            "<p:prevCondLst><p:cond evt='onPrev' delay='0'><p:tgtEl><p:sldTgt/></p:tgtEl></p:cond></p:prevCondLst>"
            "<p:nextCondLst><p:cond evt='onNext' delay='0'><p:tgtEl><p:sldTgt/></p:tgtEl></p:cond></p:nextCondLst></p:seq>"
            "</p:childTnLst></p:cTn></p:par></p:tnLst><p:bldLst><p:bldP spid='2' grpId='0'/></p:bldLst></p:timing>");
        QCOMPARE(slide.props.value(QStringLiteral("timingXml")).toString(), expected);
        // A box with a fill is built with its background; a number it did not have goes into the timing.
        auto d2 = editDeck(1);
        deck::AnimSequence two;
        two.add(deck::makeAnim(QStringLiteral("entr.fade"), 10));
        deck::setAnimations(*d2, *d2->pages[0], two);
        QVERIFY(d2->pages[0]->props.value(QStringLiteral("timingXml")).toString().contains(QStringLiteral("<p:bldP spid=\"10\" grpId=\"0\" animBg=\"1\"/>")));
    }

    // The click steps, and the effects in them that start with or after the one before, nest as the program nests them, and the
    // part that follows another starts when it ends (delays, durations, and all).
    void animationEditNestsTheSteps()
    {
        auto d = editDeck(9);
        Page &slide = *d->pages[0];
        deck::AnimSequence seq;
        const deck::EffectStart C = deck::EffectStart::OnClick, W = deck::EffectStart::WithPrevious, A = deck::EffectStart::AfterPrevious;
        const deck::EffectStart starts[] = {C, W, A, W, C, A, A, W, C};
        for (int i = 0; i < 9; ++i) {
            deck::Anim a = deck::makeAnim(QStringLiteral("entr.fade"), 10 + i);
            a.start = starts[i];
            seq.add(a);
        }
        deck::setAnimations(*d, slide, seq);
        QCOMPARE(animOutline(slide.props.value(QStringLiteral("timingXml")).toString()),
                 (QStringList{QStringLiteral("1 0 clickEffect 10 10/0"), QStringLiteral("1 0 withEffect 11 10/0"), QStringLiteral("1 500 afterEffect 12 10/0"),
                              QStringLiteral("1 500 withEffect 13 10/0"), QStringLiteral("2 0 clickEffect 14 10/0"), QStringLiteral("2 500 afterEffect 15 10/0"),
                              QStringLiteral("2 1000 afterEffect 16 10/0"), QStringLiteral("2 1000 withEffect 17 10/0"), QStringLiteral("3 0 clickEffect 18 10/0")}));
        QCOMPARE(seq.clicks(), 3);
        QCOMPARE(seq.clickOf(3), 1);
        QCOMPARE(seq.clickOf(8), 3);
        // Those that start when the slide shows: the click step is marked to begin by itself.
        deck::AnimSequence early;
        for (int i = 0; i < 3; ++i) {
            deck::Anim a = deck::makeAnim(QStringLiteral("entr.fade"), 10 + i);
            a.start = i == 0 ? W : i == 1 ? A : C;
            early.add(a);
        }
        deck::setAnimations(*d, slide, early);
        const QString xml = slide.props.value(QStringLiteral("timingXml")).toString();
        QVERIFY(xml.contains(QStringLiteral("<p:cond evt=\"onBegin\" delay=\"0\"><p:tn val=\"2\"/></p:cond>")));
        QCOMPARE(animOutline(xml), (QStringList{QStringLiteral("0 0 withEffect 10 10/0"), QStringLiteral("0 500 afterEffect 11 10/0"), QStringLiteral("1 0 clickEffect 12 10/0")}));
        QCOMPARE(deck::readAnimations(slide).effects[0].start, W);
        // Delays and durations: a part starts after the delay and length of what came before it in its step.
        deck::AnimSequence timed;
        deck::Anim p0 = deck::makeAnim(QStringLiteral("entr.fade"), 10);
        p0.delay = 1000;
        deck::Anim p1 = deck::makeAnim(QStringLiteral("entr.wipe"), 11);
        p1.start = A;
        p1.delay = 500;
        p1.duration = 2000;
        deck::Anim p2 = deck::makeAnim(QStringLiteral("entr.fade"), 12);
        p2.start = W;
        p2.delay = 2000;
        deck::Anim p3 = deck::makeAnim(QStringLiteral("entr.fade"), 13);
        p3.start = A;
        timed.add(p0);
        timed.add(p1);
        timed.add(p2);
        timed.add(p3);
        deck::setAnimations(*d, slide, timed);
        QCOMPARE(animOutline(slide.props.value(QStringLiteral("timingXml")).toString()),
                 (QStringList{QStringLiteral("1 0 clickEffect 10 10/0"), QStringLiteral("1 1500 afterEffect 11 22/4"), QStringLiteral("1 1500 withEffect 12 10/0"),
                              QStringLiteral("1 4000 afterEffect 13 10/0")}));
        QCOMPARE(timed.beginOf(1), 1500 + 500);
        QCOMPARE(timed.endOf(3), 4000 + 500);
    }

    // What the presentation program writes for effects reads as the kind it is, with its own settings: an exit that flies
    // out to the bottom, and a fade with a delay, smooth start, and repeats.
    void animationEditReadsWhatTheProgramWrites()
    {
        auto d = editDeck();
        Page &slide = *d->pages[0];
        const QString flyOut = animXml(
            "<p:par><p:cTn id='5' presetID='2' presetClass='exit' presetSubtype='4' fill='hold' grpId='0' nodeType='clickEffect'><p:stCondLst><p:cond delay='0'/></p:stCondLst><p:childTnLst>"
            "<p:anim calcmode='lin' valueType='num'><p:cBhvr additive='base'><p:cTn id='6' dur='500'/><p:tgtEl><p:spTgt spid='3'/></p:tgtEl><p:attrNameLst><p:attrName>ppt_x</p:attrName></p:attrNameLst></p:cBhvr>"
            "<p:tavLst><p:tav tm='0'><p:val><p:strVal val='ppt_x'/></p:val></p:tav><p:tav tm='100000'><p:val><p:strVal val='ppt_x'/></p:val></p:tav></p:tavLst></p:anim>"
            "<p:anim calcmode='lin' valueType='num'><p:cBhvr additive='base'><p:cTn id='7' dur='500'/><p:tgtEl><p:spTgt spid='3'/></p:tgtEl><p:attrNameLst><p:attrName>ppt_y</p:attrName></p:attrNameLst></p:cBhvr>"
            "<p:tavLst><p:tav tm='0'><p:val><p:strVal val='ppt_y'/></p:val></p:tav><p:tav tm='100000'><p:val><p:strVal val='1+ppt_h/2'/></p:val></p:tav></p:tavLst></p:anim>"
            "<p:set><p:cBhvr><p:cTn id='8' dur='1' fill='hold'><p:stCondLst><p:cond delay='499'/></p:stCondLst></p:cTn><p:tgtEl><p:spTgt spid='3'/></p:tgtEl><p:attrNameLst><p:attrName>style.visibility</p:attrName></p:attrNameLst></p:cBhvr><p:to><p:strVal val='hidden'/></p:to></p:set>"
            "</p:childTnLst></p:cTn></p:par>");
        auto wrap = [](const QString &effects) {
            return animXml("<p:timing xmlns:p='http://schemas.openxmlformats.org/presentationml/2006/main'><p:tnLst><p:par><p:cTn id='1' dur='indefinite' restart='never' nodeType='tmRoot'><p:childTnLst>"
                           "<p:seq concurrent='1' nextAc='seek'><p:cTn id='2' dur='indefinite' nodeType='mainSeq'><p:childTnLst>"
                           "<p:par><p:cTn id='3' fill='hold'><p:stCondLst><p:cond delay='indefinite'/></p:stCondLst><p:childTnLst><p:par><p:cTn id='4' fill='hold'><p:stCondLst><p:cond delay='0'/></p:stCondLst><p:childTnLst>")
                + effects + animXml("</p:childTnLst></p:cTn></p:par></p:childTnLst></p:cTn></p:par></p:childTnLst></p:cTn></p:seq></p:childTnLst></p:cTn></p:par></p:tnLst></p:timing>");
        };
        slide.props[QStringLiteral("timingXml")] = wrap(flyOut);
        deck::AnimSequence seq = deck::readAnimations(slide);
        QCOMPARE(seq.effects.size(), 1);
        QCOMPARE(seq.effects[0].kind, QStringLiteral("exit.fly"));
        QCOMPARE(seq.effects[0].variant, QStringLiteral("bottom"));
        QCOMPARE(seq.effects[0].duration, 500);
        QCOMPARE(seq.effects[0].shape, 3);
        QVERIFY(!seq.effects[0].custom());
        // A fade with a delay, smooth start and end, repeated twice, rewound.
        QString fade = animFadeIn(3, 1500, "withEffect", 250);
        fade.replace(QStringLiteral("presetSubtype=\"0\" fill=\"hold\""), QStringLiteral("presetSubtype=\"0\" repeatCount=\"2000\" accel=\"50000\" decel=\"50000\" fill=\"remove\" grpId=\"0\""));
        slide.props[QStringLiteral("timingXml")] = wrap(fade);
        seq = deck::readAnimations(slide);
        QCOMPARE(seq.effects.size(), 1);
        const deck::Anim &f = seq.effects[0];
        QVERIFY2(!f.custom(), "a fade with the settings the Timing dialog gives is a fade");
        QCOMPARE(f.start, deck::EffectStart::WithPrevious);
        QCOMPARE(f.delay, 250);
        QCOMPARE(f.duration, 1500);
        QVERIFY(f.smoothStart && f.smoothEnd && f.rewind);
        QCOMPARE(f.repeat, 2.0);
        // The same effect written again is the same effect (the ids aside).
        deck::setAnimations(*d, slide, seq);
        const deck::AnimSequence again = deck::readAnimations(slide);
        QCOMPARE(again.effects.size(), 1);
        QVERIFY(!again.effects[0].custom());
        QCOMPARE(again.effects[0].duration, 1500);
        QCOMPARE(again.effects[0].repeat, 2.0);
        QVERIFY(again.effects[0].rewind);
    }

    // What JeffDeck has no kind for stays as the file wrote it: it lists as Custom, can be moved, removed, and started another
    // way, and the rest of the timing is written around it.
    void animationEditKeepsWhatItDoesNotKnow()
    {
        auto d = editDeck(1);
        Page &slide = *d->pages[0];
        // Strips (entrance 18): an effect with no kind here.
        const QString strips = animNode("entr", 18, 1, "clickEffect", 0, {animShow(10, true), animFilter(10, "strips(rightDown)", true, 2000)});
        slide.props[QStringLiteral("timingXml")] = animTiming(animStep({animGroup(0, {strips})}) + animStep({animGroup(0, {animFadeIn(3, 500)})}));
        deck::AnimSequence seq = deck::readAnimations(slide);
        QCOMPARE(seq.effects.size(), 2);
        QVERIFY(seq.effects[0].custom());
        QCOMPARE(seq.effects[0].shape, 10);
        QCOMPARE(seq.effects[0].cls, deck::EffectClass::Entrance);
        QVERIFY(!seq.effects[1].custom());
        QCOMPARE(seq.effects[0].duration, 2000);
        // Written again with the fade before it, the strips' behaviors are as they were.
        seq.move(1, 0);
        QVERIFY(seq.effects[1].custom());
        deck::setAnimations(*d, slide, seq);
        const QString xml = slide.props.value(QStringLiteral("timingXml")).toString();
        QVERIFY(xml.contains(QStringLiteral("presetID=\"18\"")) && xml.contains(QStringLiteral("filter=\"strips(rightDown)\"")));
        QCOMPARE(animOutline(xml), (QStringList{QStringLiteral("1 0 clickEffect 3 10/0"), QStringLiteral("2 0 clickEffect 10 18/1")}));
        // Ids stay unique and sequential in document order.
        QDomDocument dom;
        QVERIFY(office::parseXml(xml.toUtf8(), &dom));
        QStringList ids;
        QVector<QDomElement> stack{dom.documentElement()};
        while (!stack.isEmpty()) {
            const QDomElement e = stack.takeFirst();
            if (e.localName() == QLatin1String("cTn")) ids << e.attribute(QStringLiteral("id"));
            for (QDomElement c = e.firstChildElement(); !c.isNull(); c = c.nextSiblingElement()) stack << c;
        }
        QCOMPARE(int(QSet<QString>(ids.cbegin(), ids.cend()).size()), int(ids.size()));
        // It can start with the one before, and be removed.
        seq = deck::readAnimations(slide);
        seq.effects[1].start = deck::EffectStart::WithPrevious;
        deck::setAnimations(*d, slide, seq);
        QCOMPARE(animOutline(slide.props.value(QStringLiteral("timingXml")).toString()), (QStringList{QStringLiteral("1 0 clickEffect 3 10/0"), QStringLiteral("1 0 withEffect 10 18/1")}));
        seq = deck::readAnimations(slide);
        seq.remove(1);
        deck::setAnimations(*d, slide, seq);
        QCOMPARE(deck::readAnimations(slide).effects.size(), 1);
        seq.remove(0);
        deck::setAnimations(*d, slide, seq);
        QVERIFY(!slide.props.contains(QStringLiteral("timingXml")));   // nothing left: no timing
    }

    // Removing an effect that took a click gives the click to the next effect of its step; moving and starting effects another way.
    void animationEditOrdersTheEffects()
    {
        auto d = editDeck(4);
        deck::AnimSequence seq;
        const deck::EffectStart C = deck::EffectStart::OnClick, W = deck::EffectStart::WithPrevious;
        const deck::EffectStart starts[] = {C, W, C, W};
        for (int i = 0; i < 4; ++i) {
            deck::Anim a = deck::makeAnim(QStringLiteral("entr.fade"), 10 + i);
            a.start = starts[i];
            seq.add(a);
        }
        QCOMPARE(seq.effectsOf(11), (QVector<int>{1}));
        seq.remove(0);
        QCOMPARE(seq.effects.size(), 3);
        QCOMPARE(seq.effects[0].shape, 11);
        QCOMPARE(seq.effects[0].start, C);   // the click stays
        QCOMPARE(seq.clicks(), 2);
        // Later: the effect goes after the next.
        seq.move(0, 1);
        QCOMPARE(seq.effects[1].shape, 11);
        QCOMPARE(seq.effects[0].shape, 12);
        seq.move(1, 99);   // out of range goes to the end
        QCOMPARE(seq.effects.last().shape, 11);
        seq.move(-1, 0);   // nothing
        QCOMPARE(seq.effects.size(), 3);
        // A new kind keeps what the effect aims at, how it starts, and its delay.
        deck::Anim a = deck::makeAnim(QStringLiteral("entr.wipe"), 11);
        a.start = deck::EffectStart::AfterPrevious;
        a.delay = 700;
        a.duration = 1200;
        deck::changeKind(a, *deck::effectKind(QStringLiteral("entr.fly")));
        QCOMPARE(a.kind, QStringLiteral("entr.fly"));
        QCOMPARE(a.start, deck::EffectStart::AfterPrevious);
        QCOMPARE(a.delay, 700);
        QCOMPARE(a.shape, 11);
        QCOMPARE(a.variant, QStringLiteral("bottom"));
        QCOMPARE(a.duration, 1200);
        deck::changeKind(a, *deck::effectKind(QStringLiteral("entr.appear")));
        QCOMPARE(a.duration, 0);
        deck::changeKind(a, *deck::effectKind(QStringLiteral("path.lines")));
        QCOMPARE(a.duration, 2000);
        QVERIFY(a.smoothStart && a.smoothEnd);
    }

    // A build by paragraph is one effect for each paragraph (with the ones indented below it), and back to one for the shape.
    void animationEditBuildsByParagraph()
    {
        auto d = editDeck();
        Page &slide = *d->pages[0];
        QCOMPARE(deck::paragraphGroups(*d, slide, 3), (QVector<QPair<int, int>>{{0, 0}, {1, 1}, {2, 2}}));
        deck::AnimSequence seq;
        seq.add(deck::makeAnim(QStringLiteral("entr.fade"), 3));
        deck::setByParagraph(seq, 0, true, *d, slide);
        QCOMPARE(seq.effects.size(), 3);
        QCOMPARE(seq.effects[1].firstParagraph, 1);
        QCOMPARE(seq.effects[2].start, deck::EffectStart::OnClick);
        deck::setAnimations(*d, slide, seq);
        const QString xml = slide.props.value(QStringLiteral("timingXml")).toString();
        QVERIFY(xml.contains(QStringLiteral("<p:bldP spid=\"3\" grpId=\"0\" build=\"p\"/>")));
        QVERIFY(xml.contains(QStringLiteral("<p:txEl><p:pRg st=\"2\" end=\"2\"/></p:txEl>")));
        QCOMPARE(xml.count(QStringLiteral("<p:bldP ")), 1);   // one build for the shape's three effects
        QCOMPARE(xml.count(QStringLiteral("grpId=\"0\" nodeType")), 3);
        const deck::AnimSequence back = deck::readAnimations(slide);
        QCOMPARE(back.effects.size(), 3);
        QVERIFY(!back.effects[0].custom() && back.effects[2].paragraphs());
        // Indented paragraphs go with the one above them.
        QTextDocument *story = d->storyDoc(static_cast<TextItem *>(slide.items[1].get())->storyId);
        QTextBlock second = story->findBlockByNumber(1);
        QTextCursor cur(second);
        QTextBlockFormat bf = second.blockFormat();
        bf.setProperty(tp::ListLevel, 1);
        cur.setBlockFormat(bf);
        QCOMPARE(deck::paragraphGroups(*d, slide, 3), (QVector<QPair<int, int>>{{0, 1}, {2, 2}}));
        // Back to the whole shape.
        deck::AnimSequence one = back;
        deck::setByParagraph(one, 1, false, *d, slide);
        QCOMPARE(one.effects.size(), 1);
        QVERIFY(!one.effects[0].paragraphs());
    }

    // Effects can be copied from one shape onto others (Animation Painter).
    void animationEditCopiesEffects()
    {
        auto d = editDeck(2);
        deck::AnimSequence seq;
        deck::Anim a = deck::makeAnim(QStringLiteral("entr.fly"), 10);
        a.variant = QStringLiteral("left");
        a.duration = 900;
        seq.add(a);
        seq.add(deck::makeAnim(QStringLiteral("emph.spin"), 10));
        deck::copyEffects(seq, 10, {11});
        QCOMPARE(seq.effects.size(), 4);
        QCOMPARE(seq.effects[2].shape, 11);
        QCOMPARE(seq.effects[2].variant, QStringLiteral("left"));
        QCOMPARE(seq.effects[2].duration, 900);
        QCOMPARE(seq.effects[3].kind, QStringLiteral("emph.spin"));
        QCOMPARE(int(seq.effectsOf(11).size()), 2);
    }

    // What the show plays of the effects JeffDeck makes: a fly in comes from off the slide, an exit moves out (its formulas
    // have no # in them), a spin turns, a pulse grows and returns, a split opens from the middle, and repeats play again.
    void animationEditPlaysWhatItMakes()
    {
        auto d = editDeck(1);
        Page &slide = *d->pages[0];
        auto states = [&](const deck::AnimSequence &seq, double ms) {
            deck::setAnimations(*d, slide, seq);
            const deck::Timeline tl = deck::playableTimeline(slide);
            return deck::statesAt(tl, deck::geometryOf(*d, slide), 0, ms);
        };
        const deck::Target box{10};
        // Fly in from the bottom: starts below the slide, ends where it is.
        deck::AnimSequence fly;
        fly.add(deck::makeAnim(QStringLiteral("entr.fly"), 10));
        QVERIFY(states(fly, 0)[box].offset.y() > 100);
        QCOMPARE(states(fly, 0)[box].offset.x(), 0.0);
        QCOMPARE(states(fly, 100000)[box].offset, QPointF());
        QVERIFY(states(fly, 100000)[box].visible);
        // And out to the bottom: where it is, then below.
        deck::AnimSequence out;
        out.add(deck::makeAnim(QStringLiteral("exit.fly"), 10));
        QCOMPARE(states(out, 0)[box].offset, QPointF());
        QVERIFY(states(out, 250)[box].offset.y() > 50);
        QVERIFY(!states(out, 100000)[box].visible);
        // A spin turns a full circle; grow/shrink resizes; a pulse grows and comes back.
        deck::AnimSequence spin;
        spin.add(deck::makeAnim(QStringLiteral("emph.spin"), 10));
        QVERIFY(std::abs(states(spin, 1000)[box].rotation - 180) < 1);
        QVERIFY(std::abs(states(spin, 100000)[box].rotation - 360) < 1e-6);
        deck::AnimSequence grow;
        grow.add(deck::makeAnim(QStringLiteral("emph.growshrink"), 10));
        QVERIFY(std::abs(states(grow, 100000)[box].scaleX - 1.5) < 1e-6);
        deck::AnimSequence pulse;
        pulse.add(deck::makeAnim(QStringLiteral("emph.pulse"), 10));
        QVERIFY(states(pulse, 250)[box].scaleX > 1.04);
        QVERIFY(states(pulse, 250)[box].opacity < 0.6);   // half see-through at its middle
        QVERIFY(std::abs(states(pulse, 100000)[box].scaleX - 1) < 1e-6);
        QCOMPARE(states(pulse, 100000)[box].opacity, 1.0);
        // A split from the middle shows a strip, then all.
        deck::AnimSequence split;
        deck::Anim sp = deck::makeAnim(QStringLiteral("entr.split"), 10);
        sp.variant = QStringLiteral("verticalOut");
        split.add(sp);
        const deck::TargetState half = states(split, 250)[box];
        QVERIFY(std::abs(half.clip.left() - 0.25) < 0.01 && std::abs(half.clip.width() - 0.5) < 0.01);
        sp.variant = QStringLiteral("verticalIn");
        deck::AnimSequence closing;
        closing.add(sp);
        const deck::TargetState parts = states(closing, 250)[box];
        QVERIFY(!parts.clip2.isNull());
        QVERIFY(std::abs(parts.clip.width() - 0.25) < 0.01 && std::abs(parts.clip2.right() - 1) < 0.01);
        // Repeated twice, an effect plays twice: a spin of 1 s by 90 degrees is 45 halfway, and halfway through the second run is 45 again.
        deck::AnimSequence twice;
        deck::Anim t = deck::makeAnim(QStringLiteral("emph.spin"), 10);
        t.duration = 1000;
        t.amount = 90;
        t.repeat = 2;
        twice.add(t);
        QVERIFY(std::abs(states(twice, 500)[box].rotation - 45) < 1);
        QVERIFY(std::abs(states(twice, 1500)[box].rotation - 45) < 1);
        QVERIFY(std::abs(states(twice, 100000)[box].rotation - 90) < 1);
        // Rewound, it goes back when it ends.
        t.repeat = 1;
        t.rewind = true;
        deck::AnimSequence rewound;
        rewound.add(t);
        QVERIFY(std::abs(states(rewound, 500)[box].rotation - 45) < 1);
        QCOMPARE(states(rewound, 100000)[box].rotation, 0.0);
    }

    // An effect plays smoothly when the effect says so, not only when each behavior does.
    void animationEditSmoothness()
    {
        auto d = editDeck(1);
        Page &slide = *d->pages[0];
        deck::AnimSequence seq;
        deck::Anim a = deck::makeAnim(QStringLiteral("emph.spin"), 10);
        a.duration = 1000;
        seq.add(a);
        auto at = [&](const deck::AnimSequence &s, double ms) {
            deck::setAnimations(*d, slide, s);
            return deck::statesAt(deck::playableTimeline(slide), deck::geometryOf(*d, slide), 0, ms)[deck::Target{10}].rotation;
        };
        QVERIFY(std::abs(at(seq, 250) - 90) < 1e-6);   // straight: a quarter of the way is a quarter turn
        seq.effects[0].smoothStart = true;
        seq.effects[0].smoothEnd = true;
        QVERIFY(at(seq, 250) < 80);                    // slow at the start
        QVERIFY(std::abs(at(seq, 500) - 180) < 1e-6);
    }

    // The builds are listed by where the shapes are on the slide, as the presentation program lists them, whatever order the
    // effects play in; a shape with two effects has two builds, numbered from 0.
    void animationEditBuildsListByShape()
    {
        auto d = editDeck(2);
        Page &slide = *d->pages[0];
        deck::AnimSequence seq;
        seq.add(deck::makeAnim(QStringLiteral("entr.fade"), 11));
        seq.add(deck::makeAnim(QStringLiteral("entr.fade"), 10));
        seq.add(deck::makeAnim(QStringLiteral("entr.fade"), 3));
        deck::setAnimations(*d, slide, seq);
        const QString xml = slide.props.value(QStringLiteral("timingXml")).toString();
        const qsizetype a = xml.indexOf(QStringLiteral("<p:bldP spid=\"3\"")), b = xml.indexOf(QStringLiteral("<p:bldP spid=\"10\"")), c = xml.indexOf(QStringLiteral("<p:bldP spid=\"11\""));
        QVERIFY(a > 0 && b > a && c > b);
        deck::AnimSequence two;
        two.add(deck::makeAnim(QStringLiteral("entr.fade"), 10));
        two.add(deck::makeAnim(QStringLiteral("emph.spin"), 10));
        deck::setAnimations(*d, slide, two);
        const QString twoXml = slide.props.value(QStringLiteral("timingXml")).toString();
        QVERIFY(twoXml.contains(QStringLiteral("<p:bldP spid=\"10\" grpId=\"0\" animBg=\"1\"/><p:bldP spid=\"10\" grpId=\"1\" animBg=\"1\"/>")));
        QCOMPARE(twoXml.count(QStringLiteral("nodeType=\"clickEffect\"")), 2);
        QVERIFY(twoXml.contains(QStringLiteral("grpId=\"1\" nodeType")));
    }

    // Saved, the effects of shapes the slide no longer has are left out and the rest stay, in a file that reads back; a shape
    // that was given a number to be animated keeps it, so its effect is still on it.
    void animationEditSavesOnlyEffectsOfShapesThatAreThere()
    {
        auto d = editDeck(2);
        Page &slide = *d->pages[0];
        // A shape new to the file has no number: animating it gives it one, and it is written with it.
        auto fresh = std::make_shared<ShapeItem>();
        fresh->name = QStringLiteral("Fresh");
        fresh->rect = QRectF(400, 100, 80, 40);
        slide.items.push_back(fresh);
        QCOMPARE(fresh->sourceId, 0);
        const int number = deck::shapeNumber(slide, fresh->id);
        QVERIFY(number > 11);   // past the numbers the boxes have
        QCOMPARE(deck::shapeNumber(slide, fresh->id), number);   // the same again
        deck::AnimSequence seq;
        seq.add(deck::makeAnim(QStringLiteral("entr.fade"), 10));
        seq.add(deck::makeAnim(QStringLiteral("entr.fly"), number));
        seq.add(deck::makeAnim(QStringLiteral("exit.fade"), 11));
        deck::setAnimations(*d, slide, seq);
        QString err;
        QStringList skipped;
        QByteArray bytes = deck::exportPresentation(*d, &err, &skipped);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        auto back = deck::importPresentation(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        deck::AnimSequence read = deck::readAnimations(*back->pages[0]);
        QCOMPARE(read.effects.size(), 3);
        QVERIFY(!read.effects[0].custom() && !read.effects[1].custom() && !read.effects[2].custom());
        // Each still aims at the shape it did, by name.
        auto nameOf = [&](const Document &doc, int shape) {
            QString name;
            walkItems(doc.pages[0]->items, [&](const ItemPtr &it) {
                if (it->sourceId == shape) name = it->name;
            });
            return name;
        };
        QCOMPARE(nameOf(*back, read.effects[0].shape), QStringLiteral("Box 1"));
        QCOMPARE(nameOf(*back, read.effects[1].shape), QStringLiteral("Fresh"));
        QCOMPARE(nameOf(*back, read.effects[2].shape), QStringLiteral("Box 2"));
        // Delete "Box 1": its effect is not written, the others are, and the file says so.
        for (auto it = slide.items.begin(); it != slide.items.end(); ++it)
            if ((*it)->name == QLatin1String("Box 1")) {
                slide.items.erase(it);
                break;
            }
        skipped.clear();
        bytes = deck::exportPresentation(*d, &err, &skipped);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        back = deck::importPresentation(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        read = deck::readAnimations(*back->pages[0]);
        QCOMPARE(read.effects.size(), 2);
        QCOMPARE(nameOf(*back, read.effects[0].shape), QStringLiteral("Fresh"));
        QCOMPARE(nameOf(*back, read.effects[1].shape), QStringLiteral("Box 2"));
        QVERIFY(!read.effects[0].custom() && read.effects[0].kind == QLatin1String("entr.fly"));
        bool noted = false;
        for (const QString &s : std::as_const(skipped)) noted |= s.startsWith(QLatin1String("Slide 1")) && s.contains(QStringLiteral("animation"));
        QVERIFY2(noted, qPrintable(skipped.join('\n')));
    }

    // The Animations tab: between Transitions and Slide Show, with its gallery, Effect Options, Add Animation, the pane, the
    // painter, and the timing controls; the commands are steps that undo, and the pane lists the effects.
    void windowAnimationsTab()
    {
        DeckWindow w;
        w.resize(1400, 900);
        w.show();
        QVERIFY2(w.ribbonErrors().isEmpty(), qPrintable(w.ribbonErrors()));
        Ribbon *r = w.ribbon();
        int transitions = -1, animations = -1, show = -1;
        for (int i = 0; i < r->tabCount(); ++i) {
            if (r->tabName(i) == QLatin1String("Transitions")) transitions = i;
            if (r->tabName(i) == QLatin1String("Animations")) animations = i;
            if (r->tabName(i) == QLatin1String("Slide Show")) show = i;
        }
        QVERIFY(animations > 0);
        QCOMPARE(animations, transitions + 1);
        QCOMPARE(show, animations + 1);
        for (const char *id : {"anim.preview", "anim.pane", "anim.painter", "anim.earlier", "anim.later", "anim.none", "anim.options", "anim.timing", "anim.remove", "anim.set.entr.fade", "anim.add.exit.fly"})
            QVERIFY2(w.act(QString::fromLatin1(id)), id);
        QVERIFY(r->findChild<Gallery *>(QStringLiteral("animationGallery")));
        Editor *ed = w.editor();
        auto slidePage = [ed]() -> Page & { return *ed->doc()->pages[0]; };
        ed->doc()->storyDoc(static_cast<TextItem *>(slidePage().items[1].get())->storyId)->setPlainText(QStringLiteral("One\nTwo\nThree"));
        QVERIFY(!slidePage().props.contains(QStringLiteral("timingXml")));
        QVERIFY(!w.act("anim.preview")->isEnabled());
        // Nothing selected, nothing happens.
        w.act("anim.set.entr.fade")->trigger();
        QVERIFY(!slidePage().props.contains(QStringLiteral("timingXml")));
        // A shape selected: the effect is made, on a click, and undoes.
        ed->select(slidePage().items[0]->id);
        w.act("anim.set.entr.fade")->trigger();
        deck::AnimSequence seq = deck::readAnimations(slidePage());
        QCOMPARE(seq.effects.size(), 1);
        QCOMPARE(seq.effects[0].kind, QStringLiteral("entr.fade"));
        QCOMPARE(seq.effects[0].shape, slidePage().items[0]->sourceId);
        QVERIFY(slidePage().items[0]->sourceId > 0);
        QVERIFY(w.act("anim.preview")->isEnabled());
        auto *pane = w.animationPane();
        QVERIFY(pane);
        QCOMPARE(pane->rowCount(), 1);
        QVERIFY(pane->list()->item(0)->text().contains(QStringLiteral("Fade")));
        // Another effect on the same shape replaces the first; Add Animation adds one.
        w.act("anim.set.entr.fly")->trigger();
        seq = deck::readAnimations(slidePage());
        QCOMPARE(seq.effects.size(), 1);
        QCOMPARE(seq.effects[0].kind, QStringLiteral("entr.fly"));
        w.act("anim.add.emph.spin")->trigger();
        seq = deck::readAnimations(slidePage());
        QCOMPARE(seq.effects.size(), 2);
        QCOMPARE(seq.effects[1].kind, QStringLiteral("emph.spin"));
        QCOMPARE(pane->rowCount(), 2);
        // The timing controls follow the effect picked.
        auto *start = r->findChild<QComboBox *>(QStringLiteral("animStartBox"));
        auto *duration = r->findChild<QDoubleSpinBox *>(QStringLiteral("animDuration"));
        auto *delay = r->findChild<QDoubleSpinBox *>(QStringLiteral("animDelay"));
        QVERIFY(start && duration && delay);
        pane->list()->setCurrentRow(1, QItemSelectionModel::ClearAndSelect);
        QCOMPARE(int(ed->selection().size()), 1);   // the row's shape is selected on the slide
        QCOMPARE(duration->value(), 2.0);           // the spin takes 2 seconds
        QCOMPARE(start->currentData().toInt(), int(deck::EffectStart::OnClick));
        duration->setValue(1.25);
        delay->setValue(0.5);
        start->setCurrentIndex(start->findData(int(deck::EffectStart::AfterPrevious)));
        Q_EMIT start->activated(start->currentIndex());
        seq = deck::readAnimations(slidePage());
        QCOMPARE(seq.effects[1].duration, 1250);
        QCOMPARE(seq.effects[1].delay, 500);
        QCOMPARE(seq.effects[1].start, deck::EffectStart::AfterPrevious);
        QCOMPARE(seq.effects[0].duration, 500);   // the other is as it was
        // Each was a step.
        ed->undo();
        QCOMPARE(deck::readAnimations(slidePage()).effects[1].start, deck::EffectStart::OnClick);
        ed->undo();
        QCOMPARE(deck::readAnimations(slidePage()).effects[1].delay, 0);
        ed->undo();
        QCOMPARE(deck::readAnimations(slidePage()).effects[1].duration, 2000);
        // Re-Order from the pane: the picked effect moves earlier, and later.
        pane->list()->setCurrentRow(1, QItemSelectionModel::ClearAndSelect);
        Q_EMIT pane->reorderRequested(-1);
        seq = deck::readAnimations(slidePage());
        QCOMPARE(seq.effects[0].kind, QStringLiteral("emph.spin"));
        w.act("anim.later")->trigger();
        QCOMPARE(deck::readAnimations(slidePage()).effects[1].kind, QStringLiteral("emph.spin"));
        // Remove, and None.
        Q_EMIT pane->removeRequested({1});
        QCOMPARE(int(deck::readAnimations(slidePage()).effects.size()), 1);
        w.act("anim.none")->trigger();
        QVERIFY(!slidePage().props.contains(QStringLiteral("timingXml")));
    }

    // Effect Options lists what the effect picked can do: its directions, its amounts, and by paragraph for text; each choice is a step.
    void windowAnimationEffectOptions()
    {
        DeckWindow w;
        w.show();
        Editor *ed = w.editor();
        auto slidePage = [ed]() -> Page & { return *ed->doc()->pages[0]; };
        ed->doc()->storyDoc(static_cast<TextItem *>(slidePage().items[1].get())->storyId)->setPlainText(QStringLiteral("One\nTwo\nThree"));
        QMenu *menu = nullptr;
        for (QToolButton *b : w.ribbon()->findChildren<QToolButton *>())
            if (b->defaultAction() && b->defaultAction()->objectName() == QLatin1String("ribbon.animEffectOptions") && b->menu()) menu = b->menu();
        QVERIFY(menu);
        auto texts = [&] {
            Q_EMIT menu->aboutToShow();
            QStringList out;
            for (QAction *a : menu->actions()) out << a->text();
            return out;
        };
        QCOMPARE(texts(), (QStringList{QStringLiteral("No Effect Options")}));
        ed->select(slidePage().items[1]->id);
        w.act("anim.set.entr.fly")->trigger();
        const QStringList fly = texts();
        QVERIFY(fly.contains(QStringLiteral("From Left")) && fly.contains(QStringLiteral("From Bottom-Right")) && fly.contains(QStringLiteral("By Paragraph")));
        auto choose = [&](const QString &text) {
            Q_EMIT menu->aboutToShow();
            for (QAction *a : menu->actions())
                if (a->text() == text) {
                    a->trigger();
                    return true;
                }
            return false;
        };
        QVERIFY(choose(QStringLiteral("From Left")));
        QCOMPARE(deck::readAnimations(slidePage()).effects[0].variant, QStringLiteral("left"));
        QVERIFY(choose(QStringLiteral("By Paragraph")));
        QCOMPARE(int(deck::readAnimations(slidePage()).effects.size()), 3);   // a paragraph each
        QCOMPARE(deck::readAnimations(slidePage()).effects[2].variant, QStringLiteral("left"));
        QVERIFY(choose(QStringLiteral("From Top")));
        for (const deck::Anim &a : deck::readAnimations(slidePage()).effects) QCOMPARE(a.variant, QStringLiteral("top"));   // the build changes together
        QVERIFY(choose(QStringLiteral("As One Object")));
        QCOMPARE(int(deck::readAnimations(slidePage()).effects.size()), 1);
        // Amounts: grow/shrink and spin.
        w.act("anim.set.emph.growshrink")->trigger();
        QVERIFY(texts().contains(QStringLiteral("Huge")));
        QVERIFY(choose(QStringLiteral("Huge")));
        QCOMPARE(deck::readAnimations(slidePage()).effects[0].amount, 400.0);
        QVERIFY(choose(QStringLiteral("Horizontal")));
        QCOMPARE(deck::readAnimations(slidePage()).effects[0].variant, QStringLiteral("horizontal"));
        w.act("anim.set.emph.spin")->trigger();
        QVERIFY(choose(QStringLiteral("Half Spin")));
        QCOMPARE(deck::readAnimations(slidePage()).effects[0].amount, 180.0);
        QVERIFY(choose(QStringLiteral("Counterclockwise")));
        QCOMPARE(deck::readAnimations(slidePage()).effects[0].variant, QStringLiteral("ccw"));
        // A motion path: its paths.
        w.act("anim.set.path.shapes")->trigger();
        QVERIFY(texts().contains(QStringLiteral("5 Point Star")));
        QVERIFY(choose(QStringLiteral("5 Point Star")));
        QCOMPARE(deck::readAnimations(slidePage()).effects[0].variant, QStringLiteral("p5"));
    }

    // The dialog for one effect shows its settings and gives them back.
    void animationOptionsDialogReadsAndGives()
    {
        deck::Anim a = deck::makeAnim(QStringLiteral("entr.fly"), 3);
        a.delay = 500;
        a.duration = 1500;
        a.smoothStart = true;
        a.repeat = 3;
        AnimationOptionsDialog dlg(a, true, AnimationOptionsDialog::TimingTab);
        QCOMPARE(dlg.findChild<QTabWidget *>()->currentIndex(), int(AnimationOptionsDialog::TimingTab));
        QCOMPARE(dlg.findChild<QDoubleSpinBox *>(QStringLiteral("animDelay"))->value(), 0.5);
        QCOMPARE(dlg.findChild<QDoubleSpinBox *>(QStringLiteral("animDuration"))->value(), 1.5);
        QVERIFY(dlg.findChild<QCheckBox *>(QStringLiteral("animSmoothStart"))->isChecked());
        QVERIFY(!dlg.findChild<QCheckBox *>(QStringLiteral("animSmoothEnd"))->isChecked());
        QCOMPARE(dlg.findChild<QComboBox *>(QStringLiteral("animRepeat"))->currentData().toInt(), 3);
        QVERIFY(!dlg.byParagraph());
        auto *variant = dlg.findChild<QComboBox *>(QStringLiteral("animVariant"));
        variant->setCurrentIndex(variant->findData(QStringLiteral("right")));
        dlg.findChild<QDoubleSpinBox *>(QStringLiteral("animDuration"))->setValue(2.25);
        dlg.findChild<QCheckBox *>(QStringLiteral("animRewind"))->setChecked(true);
        dlg.findChild<QRadioButton *>(QStringLiteral("animByParagraph"))->setChecked(true);
        const deck::Anim r = dlg.result();
        QCOMPARE(r.variant, QStringLiteral("right"));
        QCOMPARE(r.duration, 2250);
        QCOMPARE(r.delay, 500);
        QVERIFY(r.rewind && r.smoothStart);
        QVERIFY(dlg.byParagraph());
        // An appearing shape has no length to set, and an effect from another program offers only how it starts.
        AnimationOptionsDialog d2(deck::makeAnim(QStringLiteral("entr.appear"), 3), false, AnimationOptionsDialog::EffectTab);
        QVERIFY(!d2.findChild<QDoubleSpinBox *>(QStringLiteral("animDuration"))->isEnabled());
        QVERIFY(!d2.findChild<QRadioButton *>(QStringLiteral("animByParagraph"))->isEnabled());
        deck::Anim custom;
        custom.cls = deck::EffectClass::Entrance;
        custom.shape = 3;
        custom.start = deck::EffectStart::WithPrevious;
        AnimationOptionsDialog d3(custom, true, AnimationOptionsDialog::TimingTab);
        QVERIFY(!d3.findChild<QDoubleSpinBox *>(QStringLiteral("animDelay"))->isEnabled());
        QCOMPARE(d3.result().start, deck::EffectStart::WithPrevious);
    }

    // Preview plays the slide's effects over the slide and hides itself when they are over; the numbers sit by the shapes while
    // the tab or the pane shows, and not otherwise.
    void windowAnimationPreviewAndNumbers()
    {
        DeckWindow w;
        w.resize(1300, 800);
        w.show();
        Editor *ed = w.editor();
        auto slidePage = [ed]() -> Page & { return *ed->doc()->pages[0]; };
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        ed->select(slidePage().items[0]->id);
        w.act("anim.set.entr.fade")->trigger();
        ed->select(slidePage().items[1]->id);
        w.act("anim.set.entr.fly")->trigger();
        QCOMPARE(int(w.canvas()->animationBadges().size()), 0);
        w.ribbon()->showTab(w.ribbon()->tab(QStringLiteral("Animations")));
        QCOMPARE(int(w.canvas()->animationBadges().size()), 2);
        QCOMPARE(w.canvas()->animationBadges()[1].text, QStringLiteral("2"));
        w.ribbon()->showTab(w.ribbon()->tab(QStringLiteral("Home")));
        QCOMPARE(int(w.canvas()->animationBadges().size()), 0);
        w.showAnimationPane(true);
        QVERIFY(w.act("anim.pane")->isChecked());
        QTRY_VERIFY(w.animationPane()->isVisible());
        QCOMPARE(int(w.canvas()->animationBadges().size()), 2);   // the pane shows them too
        w.showAnimationPane(false);
        QVERIFY(!w.act("anim.pane")->isChecked());
        QCOMPARE(int(w.canvas()->animationBadges().size()), 0);
        w.act("anim.preview")->trigger();
        auto *preview = w.canvas()->findChild<AnimationPreview *>(QStringLiteral("animationPreview"));
        QVERIFY(preview);
        QVERIFY(preview->isPlaying());
        QTRY_VERIFY2_WITH_TIMEOUT(!w.canvas()->findChild<AnimationPreview *>(QStringLiteral("animationPreview")), "the preview ends", 8000);
    }

    // What an effect does to its shape when it is over: hide it when the effect ends, or at the next click. It is written as the
    // presentation program writes it, reads back, and plays that way in the show.
    void animationEditHidesAfterAnEffect()
    {
        auto d = editDeck(2);
        Page &slide = *d->pages[0];
        deck::AnimSequence seq;
        deck::Anim a = deck::makeAnim(QStringLiteral("entr.fade"), 10);
        a.after = deck::AfterEffect::Hide;
        deck::Anim b = deck::makeAnim(QStringLiteral("emph.spin"), 11);
        b.after = deck::AfterEffect::HideOnNextClick;
        seq.add(a);
        seq.add(b);
        seq.add(deck::makeAnim(QStringLiteral("entr.appear"), 3));
        deck::setAnimations(*d, slide, seq);
        const QString xml = slide.props.value(QStringLiteral("timingXml")).toString();
        // The first effect's time node is 5; its hiding ends with it.
        QVERIFY(xml.contains(QStringLiteral("<p:subTnLst><p:set><p:cBhvr override=\"childStyle\"><p:cTn dur=\"1\" fill=\"hold\" display=\"0\" masterRel=\"sameClick\" afterEffect=\"1\">"
                                            "<p:stCondLst><p:cond evt=\"end\" delay=\"0\"><p:tn val=\"5\"/></p:cond></p:stCondLst></p:cTn>")));
        QVERIFY(xml.contains(QStringLiteral("masterRel=\"nextClick\" afterEffect=\"1\"/>")));
        const deck::AnimSequence back = deck::readAnimations(slide);
        QCOMPARE(int(back.effects.size()), 3);
        QVERIFY(!back.effects[0].custom() && !back.effects[1].custom());
        QCOMPARE(back.effects[0].after, deck::AfterEffect::Hide);
        QCOMPARE(back.effects[1].after, deck::AfterEffect::HideOnNextClick);
        QCOMPARE(back.effects[2].after, deck::AfterEffect::None);
        // Played: gone after its effect, and the second at the click after it.
        const deck::Timeline tl = deck::playableTimeline(slide);
        const deck::Geometry g = deck::geometryOf(*d, slide);
        auto visible = [&](int done, double ms, int shape) { return deck::statesAt(tl, g, done, ms).value(deck::Target{shape}).visible; };
        QVERIFY(visible(0, 250, 10));     // while its fade plays, it is there
        QVERIFY(!visible(1, -1, 10));     // and hidden when it ends
        QVERIFY(visible(2, -1, 11));      // the spin is over, and the shape stays...
        QVERIFY(!visible(3, -1, 11));     // ...until the next click: the step after it hides it
        QVERIFY(visible(3, -1, 3));       // as the third step shows its own shape
        QCOMPARE(int(tl.steps.size()), 3);
        // Changing the kind of an effect keeps what it does when it is over, unless the kind is an exit.
        deck::Anim c = a;
        deck::changeKind(c, *deck::effectKind(QStringLiteral("entr.wipe")));
        QCOMPARE(c.after, deck::AfterEffect::Hide);
        deck::changeKind(c, *deck::effectKind(QStringLiteral("exit.wipe")));
        QCOMPARE(c.after, deck::AfterEffect::None);
        // The dialog gives it back.
        AnimationOptionsDialog dlg(a, false, AnimationOptionsDialog::EffectTab);
        auto *after = dlg.findChild<QComboBox *>(QStringLiteral("animAfter"));
        QVERIFY(after && after->isEnabled());
        QCOMPARE(after->currentData().toInt(), int(deck::AfterEffect::Hide));
        after->setCurrentIndex(after->findData(int(deck::AfterEffect::HideOnNextClick)));
        QCOMPARE(dlg.result().after, deck::AfterEffect::HideOnNextClick);
        AnimationOptionsDialog exit(deck::makeAnim(QStringLiteral("exit.fade"), 3), false, AnimationOptionsDialog::EffectTab);
        QVERIFY(!exit.findChild<QComboBox *>(QStringLiteral("animAfter"))->isEnabled());
    }

    // After Animation: dim to a color. It is written as the reference program writes it (an animClr of the color property, dimming at the next click, with a
    // plain srgbClr or schemeClr color), reads back as the same effect (not a kept one), plays as a tint that comes at the next click, and shows in the picture.
    // A color with a transform is a kept effect.
    // Fails when off: yes (with the dim not read back, the effect is kept as written and has no dim).
    void animationEditDimsAfterAnEffect()
    {
        auto d = showDeck(1);
        Page &slide = *d->pages[0];
        numberShowShapes(slide);
        auto box = std::make_shared<ShapeItem>();
        box->rect = QRectF(600, 380, 120, 80);
        box->fill = Fill::solid(ColorRef::rgb(QColor(200, 60, 40)));
        box->sourceId = 7;
        slide.items.push_back(box);
        const QString blue = ColorRef::rgb(QColor(0x33, 0x66, 0x99)).toString(), accent = ColorRef::scheme(Accent2).toString();
        deck::AnimSequence seq;
        deck::Anim a = deck::makeAnim(QStringLiteral("entr.fade"), 7);
        a.duration = 1000;
        a.after = deck::AfterEffect::Dim;
        a.dimColor = blue;
        deck::Anim b = deck::makeAnim(QStringLiteral("emph.spin"), 3);
        b.after = deck::AfterEffect::Dim;
        b.dimColor = accent;
        seq.add(a);
        seq.add(b);
        seq.add(deck::makeAnim(QStringLiteral("emph.spin"), 3));
        deck::setAnimations(*d, slide, seq);
        const QString xml = slide.props.value(QStringLiteral("timingXml")).toString();
        QVERIFY(xml.contains(QStringLiteral("<p:subTnLst><p:animClr clrSpc=\"rgb\" dir=\"cw\"><p:cBhvr override=\"childStyle\"><p:cTn dur=\"1\" fill=\"hold\" display=\"0\" masterRel=\"nextClick\" afterEffect=\"1\"/>"
                                            "<p:tgtEl><p:spTgt spid=\"")));
        QVERIFY(xml.contains(QStringLiteral("<p:attrNameLst><p:attrName>ppt_c</p:attrName></p:attrNameLst></p:cBhvr><p:to><a:srgbClr val=\"336699\"/></p:to></p:animClr>")));
        QVERIFY(xml.contains(QStringLiteral("<p:to><a:schemeClr val=\"accent2\"/></p:to>")));
        // It reads back as the same two effects, each still one JeffDeck made.
        const deck::AnimSequence back = deck::readAnimations(slide);
        QCOMPARE(int(back.effects.size()), 3);
        QVERIFY(!back.effects[0].custom() && !back.effects[1].custom());
        QCOMPARE(back.effects[0].after, deck::AfterEffect::Dim);
        QCOMPARE(back.effects[0].dimColor, blue);
        QCOMPARE(back.effects[1].dimColor, accent);
        // Written again from what was read, it is the same bytes.
        deck::setAnimations(*d, slide, back);
        QCOMPARE(slide.props.value(QStringLiteral("timingXml")).toString(), xml);
        // A color with a transform has no place in an effect JeffDeck makes: it is kept as written, and plays all the same.
        QString lumped = xml;
        lumped.replace(QStringLiteral("<a:srgbClr val=\"336699\"/>"), QStringLiteral("<a:srgbClr val=\"336699\"><a:lumMod val=\"50000\"/></a:srgbClr>"));
        slide.props[QStringLiteral("timingXml")] = lumped;
        QVERIFY(deck::readAnimations(slide).effects[0].custom());
        slide.props[QStringLiteral("timingXml")] = xml;
        // Played: no tint while the effect plays or until the next click, the color then, and a theme color as the theme has it.
        const deck::Timeline tl = deck::playableTimeline(slide);
        const deck::Geometry g = deck::geometryOf(*d, slide);
        QVERIFY(deck::statesAt(tl, g, 0, 500).value(deck::Target{7}).tint.isEmpty());
        QVERIFY(deck::statesAt(tl, g, 1, -1).value(deck::Target{7}).tint.isEmpty());
        QCOMPARE(deck::statesAt(tl, g, 2, -1).value(deck::Target{7}).tint, blue);
        QVERIFY(deck::statesAt(tl, g, 2, -1).value(deck::Target{3}).tint.isEmpty());
        QCOMPARE(deck::statesAt(tl, g, 3, -1).value(deck::Target{3}).tint, accent);
        QVERIFY(deck::statesAt(tl, g, 0, -1).value(deck::Target{7}).tint.isEmpty());
        // Painted: the box is its own color, then (7 parts in 10) the dim color.
        LayoutCache cache;
        auto frame = [&](int done) {
            const deck::States states = deck::statesAt(tl, g, done, -1);
            return paintedSlide(d.get(), &cache, 0, [&](PaintContext &ctx) { deck::animate(ctx, *d, states); });
        };
        auto middle = [](const QImage &img) { return img.pixelColor(660, 420); };
        QCOMPARE(middle(frame(0)), QColor(Qt::white));   // not in yet
        QCOMPARE(middle(frame(1)), QColor(200, 60, 40));   // in, and not dimmed before the next click
        const QColor dimmed = middle(frame(2));
        QVERIFY2(qAbs(dimmed.red() - qRound(200 * 0.3 + 0x33 * 0.7)) <= 3 && qAbs(dimmed.green() - qRound(60 * 0.3 + 0x66 * 0.7)) <= 3 && qAbs(dimmed.blue() - qRound(40 * 0.3 + 0x99 * 0.7)) <= 3, qPrintable(dimmed.name()));
        // The pane's box gives the color back, and a tinted theme color is changed to the color it shows (the file has no form for it).
        AnimationOptionsDialog dlg(back.effects[0], false, AnimationOptionsDialog::EffectTab, nullptr, d->colors);
        auto *after = dlg.findChild<QComboBox *>(QStringLiteral("animAfter"));
        auto *color = dlg.findChild<ColorButton *>(QStringLiteral("animDimColor"));
        QVERIFY(after && color && color->isEnabled());
        QCOMPARE(dlg.result().dimColor, blue);
        color->setCurrent(ColorRef::scheme(Accent1, 40));
        const ColorRef shown = ColorRef::fromString(dlg.result().dimColor);
        QCOMPARE(shown.kind(), ColorRef::Rgb);
        QCOMPARE(shown.rgbValue().rgb(), ColorRef::scheme(Accent1, 40).resolve(d->colors).rgb());
        color->setCurrent(ColorRef::scheme(Accent3));
        QCOMPARE(dlg.result().dimColor, ColorRef::scheme(Accent3).toString());
        after->setCurrentIndex(after->findData(int(deck::AfterEffect::HideOnNextClick)));
        QVERIFY(!color->isEnabled());
        QCOMPARE(dlg.result().after, deck::AfterEffect::HideOnNextClick);
    }

    // What the reference program itself writes for a dim (a shape's Appear, dimmed to plain red, and one dimmed to a theme color), as that program wrote it:
    // read as an editable dim with the color, played at the next click, and written again as the same bytes. Fails when off: yes (with the old form of the dim,
    // the reference's effects are kept as written and have no dim).
    void animationReadsTheReferenceDim()
    {
        auto d = showDeck(1);
        Page &slide = *d->pages[0];
        numberShowShapes(slide);
        auto effect = [](int id, int spid, const char *color) {
            return animXml("<p:par><p:cTn id='%1' fill='hold'><p:stCondLst><p:cond delay='indefinite'/></p:stCondLst><p:childTnLst><p:par><p:cTn id='%2' fill='hold'><p:stCondLst><p:cond delay='0'/></p:stCondLst><p:childTnLst>"
                           "<p:par><p:cTn id='%3' presetID='1' presetClass='entr' presetSubtype='0' fill='hold' grpId='0' nodeType='clickEffect'><p:stCondLst><p:cond delay='0'/></p:stCondLst><p:childTnLst>"
                           "<p:set><p:cBhvr><p:cTn id='%4' dur='1' fill='hold'><p:stCondLst><p:cond delay='0'/></p:stCondLst></p:cTn><p:tgtEl><p:spTgt spid='%5'/></p:tgtEl><p:attrNameLst><p:attrName>style.visibility</p:attrName></p:attrNameLst></p:cBhvr><p:to><p:strVal val='visible'/></p:to></p:set>"
                           "</p:childTnLst><p:subTnLst><p:animClr clrSpc='rgb' dir='cw'><p:cBhvr override='childStyle'><p:cTn dur='1' fill='hold' display='0' masterRel='nextClick' afterEffect='1'/><p:tgtEl><p:spTgt spid='%5'/></p:tgtEl>"
                           "<p:attrNameLst><p:attrName>ppt_c</p:attrName></p:attrNameLst></p:cBhvr><p:to>%6</p:to></p:animClr></p:subTnLst></p:cTn></p:par></p:childTnLst></p:cTn></p:par></p:childTnLst></p:cTn></p:par>")
                .arg(id).arg(id + 1).arg(id + 2).arg(id + 3).arg(spid).arg(QString::fromLatin1(color));
        };
        const QString timing = animTiming(effect(3, 2, "<a:srgbClr val='FF0000'/>") + effect(7, 3, "<a:schemeClr val='accent1'/>") + animSteps({animFadeIn(2, 500)}))
                                   .replace(QStringLiteral("<p:timing "), QStringLiteral("<p:timing xmlns:a='http://schemas.openxmlformats.org/drawingml/2006/main' ").replace(QLatin1Char('\''), QLatin1Char('"')));
        slide.props[QStringLiteral("timingXml")] = timing;
        const deck::AnimSequence seq = deck::readAnimations(slide);
        QCOMPARE(int(seq.effects.size()), 3);
        QVERIFY(!seq.effects[0].custom() && !seq.effects[1].custom());
        QCOMPARE(seq.effects[0].after, deck::AfterEffect::Dim);
        QCOMPARE(seq.effects[0].dimColor, ColorRef::rgb(QColor(255, 0, 0)).toString());
        QCOMPARE(seq.effects[1].dimColor, ColorRef::scheme(Accent1).toString());
        // Written again, the dim is the reference's, byte for byte.
        deck::setAnimations(*d, slide, seq);
        const QString written = slide.props.value(QStringLiteral("timingXml")).toString();
        QVERIFY(written.contains(QStringLiteral("</p:childTnLst><p:subTnLst><p:animClr clrSpc=\"rgb\" dir=\"cw\"><p:cBhvr override=\"childStyle\"><p:cTn dur=\"1\" fill=\"hold\" display=\"0\" masterRel=\"nextClick\" afterEffect=\"1\"/>"
                                             "<p:tgtEl><p:spTgt spid=\"2\"/></p:tgtEl><p:attrNameLst><p:attrName>ppt_c</p:attrName></p:attrNameLst></p:cBhvr><p:to><a:srgbClr val=\"FF0000\"/></p:to></p:animClr></p:subTnLst>")));
        QVERIFY(written.contains(QStringLiteral("<p:to><a:schemeClr val=\"accent1\"/></p:to>")));
        // Played: red once the next click comes, and the theme color after the one after.
        slide.props[QStringLiteral("timingXml")] = timing;
        const deck::Timeline tl = deck::playableTimeline(slide);
        const deck::Geometry g = deck::geometryOf(*d, slide);
        QVERIFY(deck::statesAt(tl, g, 1, -1).value(deck::Target{2}).tint.isEmpty());
        QCOMPARE(deck::statesAt(tl, g, 2, -1).value(deck::Target{2}).tint, ColorRef::rgb(QColor(255, 0, 0)).toString());
        QCOMPARE(deck::statesAt(tl, g, 3, -1).value(deck::Target{3}).tint, ColorRef::scheme(Accent1).toString());
        // The old guess (a dim that ends with the effect) is not a dim: it is kept as written and not played.
        QString old = timing;
        old.replace(QStringLiteral("masterRel=\"nextClick\""), QStringLiteral("masterRel=\"sameClick\""));
        slide.props[QStringLiteral("timingXml")] = old;
        QVERIFY(deck::readAnimations(slide).effects[0].custom());
        QVERIFY(deck::statesAt(deck::playableTimeline(slide), g, 3, -1).value(deck::Target{2}).tint.isEmpty());
    }

    // A letter is what a reader sees as one letter: a base with its accent, a joined family emoji, a pair of surrogates, Hangul, Thai with its marks, a
    // Devanagari conjunct; right-to-left text goes in the order it is read. Fails when off: yes (with letters cut at code units, each of these is more pieces).
    void animationTextLettersAreClusters()
    {
        QTextDocument story;
        auto letters = [&](const QString &text) {
            story.setPlainText(text);
            return deck::textPieces(story, -1, -1, 2);
        };
        QCOMPARE(int(letters(QStringLiteral("é")).size()), 1);
        QCOMPARE(int(letters(QStringLiteral("a é b")).size()), 3);
        QCOMPARE(int(letters(QString::fromUtf8("\xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x91\xA7\xE2\x80\x8D\xF0\x9F\x91\xA6")).size()), 1);   // a joined family
        QCOMPARE(int(letters(QString::fromUtf8("\xF0\x9F\x98\x80\xF0\x9F\x98\x80")).size()), 2);   // two surrogate pairs
        QCOMPARE(int(letters(QString::fromUtf8("\xED\x95\x9C\xEA\xB8\x80")).size()), 2);   // Hangul syllables
        QCOMPARE(int(letters(QString::fromUtf8("\xE1\x84\x92\xE1\x85\xA1\xE1\x86\xAB")).size()), 1);   // a Hangul syllable as its three jamo
        QCOMPARE(int(letters(QString::fromUtf8("\xE0\xB8\x99\xE0\xB9\x89\xE0\xB8\xB3")).size()), 1);   // Thai: a consonant with a tone mark and a vowel sign
        QCOMPARE(int(letters(QString::fromUtf8("\xE0\xB8\xAA\xE0\xB8\xA7\xE0\xB8\xB1\xE0\xB8\xAA\xE0\xB8\x94\xE0\xB8\xB5")).size()), 4);   // Thai: six code points, four letters
        QCOMPARE(int(letters(QString::fromUtf8("\xE0\xA4\x95\xE0\xA5\x8D\xE0\xA4\xB7")).size()), 1);   // Devanagari ka + virama + ssa
        // Hebrew: the first piece is the first letter read (the piece before is never after it).
        const QString hebrew = QString::fromUtf8("\xD7\xA9\xD7\x9C\xD7\x95\xD7\x9D");
        const QVector<deck::TextPiece> rtl = letters(hebrew);
        QCOMPARE(int(rtl.size()), 4);
        for (qsizetype i = 0; i < rtl.size(); ++i) QCOMPARE(story.toPlainText().mid(rtl[i].from, rtl[i].to - rtl[i].from), hebrew.mid(int(i), 1));
        // By word, spaces still belong to no piece.
        story.setPlainText(QStringLiteral("one  two\nthree"));
        QCOMPARE(int(deck::textPieces(story, -1, -1, 1).size()), 3);
    }

    // A story is cut once for as many frames as are painted of it, and again when its text changes (even to a text as long as the one before). Counted:
    // one walk for 100 frames. Fails when off: yes (with no kept cut, every frame walks).
    void animationTextCutsAreKept()
    {
        auto d = showDeck(1);
        Page &slide = *d->pages[0];
        numberShowShapes(slide);
        QTextDocument *story = d->storyDoc(static_cast<TextItem *>(slide.items[0].get())->storyId);
        story->setPlainText(QStringLiteral("one two"));
        deck::AnimSequence seq;
        deck::Anim a = deck::makeAnim(QStringLiteral("entr.fade"), 2);
        a.duration = 1000;
        a.textBuild = deck::TextBuild::ByWord;
        seq.add(a);
        deck::setAnimations(*d, slide, seq);
        const deck::Timeline tl = deck::playableTimeline(*d, slide);
        const deck::Geometry g = deck::geometryOf(*d, slide);
        LayoutCache cache;
        auto frame = [&](double ms) {
            const deck::States states = deck::statesAt(tl, g, 0, ms);
            return paintedSlide(d.get(), &cache, 0, [&](PaintContext &ctx) { deck::animate(ctx, *d, states); });
        };
        frame(300);   // (the first one cuts)
        const qint64 before = deck::textPieceWalks();
        for (int i = 0; i < 100; ++i) frame(100 + 8 * i);
        QCOMPARE(deck::textPieceWalks(), before);
        // A text as long as the one before, with its words in other places, is cut again.
        QCOMPARE(int(deck::textPieces(*story, -1, -1, 1).size()), 2);
        story->setPlainText(QStringLiteral("abcdefg"));
        QCOMPARE(int(deck::textPieces(*story, -1, -1, 1).size()), 1);
        story->setPlainText(QStringLiteral("ab cdef"));
        QCOMPARE(int(deck::textPieces(*story, -1, -1, 1).size()), 2);
        QVERIFY(deck::textPieceWalks() > before);
    }

    // What a file can multiply is bounded where it is read: the wait between two pieces of a text is at most 100% of the effect (a file saying 1000% plays as
    // 100%) or 5 seconds when it says so in time; an effect plays at most 64 behaviors; and 5,000 color animations give an effect one dim, not 5,000.
    // Fails when off: yes (the numbers asserted are the caps).
    void animationHostileTextAndColorsAreBounded()
    {
        const QString head = animXml("<p:par><p:cTn id='3' presetID='10' presetClass='entr' presetSubtype='0' fill='hold' nodeType='clickEffect'><p:stCondLst><p:cond delay='0'/></p:stCondLst>");
        auto clr = [](const QString &name, const char *color = "336699") {
            return animXml("<p:animClr clrSpc='rgb' dir='cw'><p:cBhvr override='childStyle'><p:cTn dur='1' fill='hold' display='0' masterRel='nextClick' afterEffect='1'/><p:tgtEl><p:spTgt spid='2'/></p:tgtEl>"
                           "<p:attrNameLst><p:attrName>%1</p:attrName></p:attrNameLst></p:cBhvr><p:to><a:srgbClr val='%2'/></p:to></p:animClr>").arg(name, QString::fromLatin1(color));
        };
        auto timing = [&](const QString &iterate, const QString &children, const QString &sub) {
            return animTiming(animStep({animGroup(0, {head + iterate + animXml("<p:childTnLst>") + animShow(2, true) + animFilter(2, "fade", true, 1000) + children + animXml("</p:childTnLst>") + sub + animXml("</p:cTn></p:par>")})}) + animSteps({animFadeIn(3, 100)}))
                .replace(QStringLiteral("<p:timing "), QStringLiteral("<p:timing xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "));
        };
        // 1000%: four words, and the effect is no longer than with 100%.
        const deck::Timeline wide = deck::readTimeline(timing(animXml("<p:iterate type='wd'><p:tmPct val='1000000'/></p:iterate>"), QString(), QString()));
        QCOMPARE(wide.steps[0].effects[0].iteratePct, 1.0);
        const deck::Timeline absolute = deck::readTimeline(timing(animXml("<p:iterate type='lt'><p:tmAbs val='3600000'/></p:iterate>"), QString(), QString()));
        QCOMPARE(absolute.steps[0].effects[0].iterateMs, deck::kMaxIterateMs);
        // 5,000 dims in the sub-timeline and 5,000 color animations among the behaviors: one dim, and at most 64 behaviors.
        QString many, manySub;
        for (int i = 0; i < 5000; ++i) {
            many += clr(QStringLiteral("dim"));
            manySub += clr(QStringLiteral("ppt_c"), i == 0 ? "336699" : "FF0000");
        }
        const deck::Timeline hostile = deck::readTimeline(timing(QString(), many, QStringLiteral("<p:subTnLst>") + manySub + QStringLiteral("</p:subTnLst>")));
        QCOMPARE(int(hostile.steps[0].effects[0].behaviors.size()), int(deck::kMaxEffectBehaviors));
        QCOMPARE(int(hostile.steps[1].effects.size()), 2);   // the step after has its own effect and the one implied dim
        int dims = 0;
        for (const deck::Effect &e : hostile.steps[1].effects)
            for (const deck::Behavior &b : e.behaviors) dims += b.attribute == QLatin1String("dim") ? 1 : 0;
        QCOMPARE(dims, 1);
        for (const deck::Effect &e : hostile.steps[1].effects)
            for (const deck::Behavior &b : e.behaviors)
                if (b.attribute == QLatin1String("dim")) QCOMPARE(b.to, ColorRef::rgb(QColor(0x33, 0x66, 0x99)).toString());   // the first usable one
    }

    // Animate Text: by word or by letter, a piece after the piece before (a percent of the effect's length later). It is written as an iterate
    // with a percent, reads back as the same effect (not a kept one), has the pieces the text has when the document is known, and plays one piece
    // after another. Fails when off: yes (with the iterate not read for playing, no piece is found).
    void animationTextByWordAndByLetter()
    {
        auto d = showDeck(1);
        Page &slide = *d->pages[0];
        numberShowShapes(slide);
        QTextDocument *story = d->storyDoc(static_cast<TextItem *>(slide.items[0].get())->storyId);
        story->setPlainText(QStringLiteral("one two three four five"));
        deck::AnimSequence seq;
        deck::Anim a = deck::makeAnim(QStringLiteral("entr.fade"), 2);
        a.duration = 1000;
        a.textBuild = deck::TextBuild::ByWord;
        a.textDelay = 10;
        seq.add(a);
        deck::setAnimations(*d, slide, seq);
        const QString xml = slide.props.value(QStringLiteral("timingXml")).toString();
        QVERIFY(xml.contains(QStringLiteral("</p:stCondLst><p:iterate type=\"wd\"><p:tmPct val=\"10000\"/></p:iterate><p:childTnLst>")));
        deck::AnimSequence back = deck::readAnimations(slide);
        QCOMPARE(int(back.effects.size()), 1);
        QVERIFY(!back.effects[0].custom());
        QCOMPARE(back.effects[0].textBuild, deck::TextBuild::ByWord);
        QCOMPARE(back.effects[0].textDelay, 10);
        deck::setAnimations(*d, slide, back);
        QCOMPARE(slide.props.value(QStringLiteral("timingXml")).toString(), xml);   // the same bytes
        // An interval in time (not in percent) has no form in the box: the effect is kept as written, and plays all the same.
        QString absolute = xml;
        absolute.replace(QStringLiteral("<p:tmPct val=\"10000\"/>"), QStringLiteral("<p:tmAbs val=\"100\"/>"));
        slide.props[QStringLiteral("timingXml")] = absolute;
        QVERIFY(deck::readAnimations(slide).effects[0].custom());
        QCOMPARE(deck::playableTimeline(*d, slide).steps[0].effects[0].units, 5);
        slide.props[QStringLiteral("timingXml")] = xml;
        // Five words; with no document the pieces are not known and the text plays whole.
        deck::Timeline tl = deck::playableTimeline(*d, slide);
        QCOMPARE(tl.steps[0].effects[0].units, 5);
        QCOMPARE(deck::playableTimeline(slide).steps[0].effects[0].units, 0);
        // One run is 1,000 ms; the last of five words starts four tenths of that later.
        QCOMPARE(tl.steps[0].effects[0].once(), 1400.0);
        const deck::Geometry g = deck::geometryOf(*d, slide);
        auto pieces = [&](double ms) { return deck::statesAt(tl, g, 0, ms).value(deck::Target{2}); };
        deck::TargetState mid = pieces(500);
        QCOMPARE(int(mid.pieces.size()), 5);
        QCOMPARE(mid.textBuild, 1);
        QVERIFY(mid.visible);
        for (int i = 0; i < 5; ++i) QVERIFY2(qAbs(mid.pieces[i].opacity - std::clamp((500 - 100.0 * i) / 1000, 0.0, 1.0)) < 0.01, qPrintable(QString::number(i)));
        QVERIFY(!pieces(0).visible);    // nothing is in yet
        QVERIFY(pieces(0).pieces.isEmpty());
        const deck::TargetState done = deck::statesAt(tl, g, 1, -1).value(deck::Target{2});
        QVERIFY(done.visible && done.pieces.isEmpty() && done.textBuild == 0);   // all of it, as the slide has it
        // Painted: partway there is some of the text, not none and not all of it.
        LayoutCache cache;
        auto ink = [&](const deck::TargetState &st) {
            deck::States states;
            states.insert(deck::Target{2}, st);
            const QImage img = paintedSlide(d.get(), &cache, 0, [&](PaintContext &ctx) { deck::animate(ctx, *d, states); });
            const QRect box = slide.items[0]->rect.toAlignedRect().adjusted(0, 0, 0, 0).intersected(img.rect());
            qint64 sum = 0;
            for (int y = box.top(); y <= box.bottom(); ++y)
                for (int x = box.left(); x <= box.right(); ++x) sum += 255 - qGray(img.pixel(x, y));
            return sum;
        };
        const qint64 all = ink(deck::TargetState()), part = ink(mid);
        deck::TargetState none = mid;
        for (deck::PieceState &ps : none.pieces) ps.visible = false;
        QVERIFY2(part > ink(none) && part < all, qPrintable(QStringLiteral("%1 %2 %3").arg(ink(none)).arg(part).arg(all)));
        // By letter, the letters (19) are the pieces, and the delay is theirs.
        back.effects[0].textBuild = deck::TextBuild::ByLetter;
        back.effects[0].textDelay = 20;
        deck::setAnimations(*d, slide, back);
        tl = deck::playableTimeline(*d, slide);
        QCOMPARE(tl.steps[0].effects[0].units, 19);
        QCOMPARE(tl.steps[0].effects[0].once(), 1000.0 + 18 * 200);
        QVERIFY(slide.props.value(QStringLiteral("timingXml")).toString().contains(QStringLiteral("<p:iterate type=\"lt\"><p:tmPct val=\"20000\"/>")));
        QCOMPARE(int(deck::statesAt(tl, g, 0, 1500).value(deck::Target{2}).pieces.size()), 19);
        // A text of 20,000 letters is played in at most 300 pieces (groups of neighbors), however long it is.
        story->setPlainText(QString(QStringLiteral("abcdefghi ")).repeated(2222));
        tl = deck::playableTimeline(*d, slide);
        // (19,998 letters in groups of 67: 299 pieces; 2,222 words in groups of 8: 278.)
        QCOMPARE(tl.steps[0].effects[0].units, 299);
        const deck::TargetState big = deck::statesAt(tl, g, 0, 5000).value(deck::Target{2});
        QCOMPARE(int(big.pieces.size()), 299);
        QCOMPARE(int(deck::textPieces(*story, -1, -1, 2).size()), 299);
        QCOMPARE(int(deck::textPieces(*story, -1, -1, 1).size()), 278);
        QVERIFY(ink(big) > 0);
        story->setPlainText(QStringLiteral("one two three four five"));
        QCOMPARE(int(deck::textPieces(*story, -1, -1, 1).size()), 5);
    }

    // A build by paragraph and the text by word keep each other: each paragraph's effect plays its own words, and the file has both.
    void animationTextByWordInAParagraphBuild()
    {
        auto d = showDeck(1);
        Page &slide = *d->pages[0];
        numberShowShapes(slide);
        d->storyDoc(static_cast<TextItem *>(slide.items[0].get())->storyId)->setPlainText(QStringLiteral("one two\nthree four five"));
        deck::AnimSequence seq;
        seq.add(deck::makeAnim(QStringLiteral("entr.fade"), 2));
        deck::setByParagraph(seq, 0, true, *d, slide);
        QCOMPARE(int(seq.effects.size()), 2);
        for (deck::Anim &e : seq.effects) {
            e.textBuild = deck::TextBuild::ByWord;
            e.duration = 500;
        }
        deck::setAnimations(*d, slide, seq);
        const deck::AnimSequence back = deck::readAnimations(slide);
        QCOMPARE(int(back.effects.size()), 2);
        for (const deck::Anim &e : back.effects) {
            QVERIFY(!e.custom() && e.paragraphs());
            QCOMPARE(e.textBuild, deck::TextBuild::ByWord);
        }
        const deck::Timeline tl = deck::playableTimeline(*d, slide);
        QCOMPARE(int(tl.steps.size()), 2);
        QCOMPARE(tl.steps[0].effects[0].units, 2);
        QCOMPARE(tl.steps[1].effects[0].units, 3);
        const deck::States second = deck::statesAt(tl, deck::geometryOf(*d, slide), 1, 250);
        const deck::TargetState st = second.value(deck::Target{2, 1, 1});
        QCOMPARE(int(st.pieces.size()), 3);
        QVERIFY(second.value(deck::Target{2, 0, 0}).pieces.isEmpty());   // the first paragraph is all there
    }

    // The Text Animation tab gives the choice back, and takes it away for a shape with no text.
    void animationTextBoxHasTheChoice()
    {
        deck::Anim a = deck::makeAnim(QStringLiteral("entr.fade"), 3);
        a.textBuild = deck::TextBuild::ByLetter;
        a.textDelay = 35;
        AnimationOptionsDialog dlg(a, true, AnimationOptionsDialog::TextTab);
        auto *build = dlg.findChild<QComboBox *>(QStringLiteral("animTextBuild"));
        auto *delay = dlg.findChild<QDoubleSpinBox *>(QStringLiteral("animTextDelay"));
        QVERIFY(build && delay && build->isEnabled() && delay->isEnabled());
        QCOMPARE(build->currentData().toInt(), int(deck::TextBuild::ByLetter));
        QCOMPARE(delay->value(), 35.0);
        QCOMPARE(dlg.result().textBuild, deck::TextBuild::ByLetter);
        QCOMPARE(dlg.result().textDelay, 35);
        build->setCurrentIndex(build->findData(int(deck::TextBuild::AllAtOnce)));
        QVERIFY(!delay->isEnabled());
        QCOMPARE(dlg.result().textBuild, deck::TextBuild::AllAtOnce);
        AnimationOptionsDialog none(a, false, AnimationOptionsDialog::TextTab);
        QVERIFY(!none.findChild<QComboBox *>(QStringLiteral("animTextBuild"))->isEnabled());
        QCOMPARE(none.result().textBuild, deck::TextBuild::ByLetter);   // (what it had stays)
    }

    // The app's own save and open: text by letter is kept in .pptx and in .odp (by word too, and aimed at paragraphs), nothing is said to be left out.
    // Fails when off: yes (with the iterate not written, or not read, the open has the text all at once).
    void windowTextByLetterSurvivesSaveAndOpen()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        for (const char *ext : {"pptx", "odp"}) {
            DeckWindow w;
            w.resize(1200, 800);
            w.show();
            Editor *ed = w.editor();
            triggerSlide(ed, animTiming(animSteps({animFadeIn(10, 500), animFadeIn(11, 400)})));
            Page &page = *ed->doc()->pages[0];
            deck::AnimSequence seq = deck::readAnimations(page, ed->doc());
            QCOMPARE(int(seq.effects.size()), 2);
            seq.effects[0].textBuild = deck::TextBuild::ByLetter;
            seq.effects[0].textDelay = 25;
            seq.effects[1].textBuild = deck::TextBuild::ByWord;
            seq.effects[1].textDelay = 40;
            deck::setAnimations(*ed->doc(), page, seq);
            w.setNotifier([](const QString &, const QString &) {});
            const QString path = dir.filePath(QStringLiteral("letters.") + QLatin1String(ext));
            QVERIFY2(w.saveTo(path), ext);
            if (QLatin1String(ext) == QLatin1String("odp")) {
                QString exportError;
                QStringList told;
                QVERIFY(!deck::exportOdp(*ed->doc(), false, &exportError, &told).isEmpty());
                QVERIFY2(told.isEmpty(), qPrintable(told.join(QLatin1Char('|'))));
            }
            DeckWindow second;
            QStringList opening;
            second.setNotifier([&opening](const QString &title, const QString &text) { opening << title + QStringLiteral(": ") + text; });
            QVERIFY2(second.openFile(path), ext);
            QVERIFY2(opening.isEmpty(), qPrintable(opening.join(QLatin1Char('|'))));
            const deck::AnimSequence opened = deck::readAnimations(*second.editor()->doc()->pages[0], second.editor()->doc());
            QCOMPARE(int(opened.effects.size()), 2);
            QVERIFY(!opened.effects[0].custom());
            QCOMPARE(opened.effects[0].textBuild, deck::TextBuild::ByLetter);
            QCOMPARE(opened.effects[0].textDelay, 25);
            QVERIFY(!opened.effects[1].custom());
            QCOMPARE(opened.effects[1].textBuild, deck::TextBuild::ByWord);
            QCOMPARE(opened.effects[1].textDelay, 40);
        }
    }

    // A bullet or a number is its paragraph's first word's (or first letter's): while that piece is not in, no mark of the paragraph shows to the left of the text, and
    // while it is, the bullet does. Fails when off: yes (with the bullet painted as it is, it shows before its word).
    void animationTextBulletComesWithTheFirstWord()
    {
        for (const int build : {1, 2}) {
            auto d = showDeck(1);
            Page &slide = *d->pages[0];
            numberShowShapes(slide);
            QTextDocument *story = d->storyDoc(static_cast<TextItem *>(slide.items[1].get())->storyId);
            story->setPlainText(QStringLiteral("alpha beta gamma"));
            QTextCursor c(story->begin());
            QTextBlockFormat bf = c.blockFormat();
            bf.setLeftMargin(30);
            bf.setTextIndent(-24);
            c.setBlockFormat(bf);
            QTextListFormat lf;
            lf.setStyle(QTextListFormat::ListDisc);
            lf.setProperty(tp::BulletChar, QString(QChar(0x25CF)));
            lf.setProperty(tp::BulletFont, QStringLiteral("Arial"));
            c.createList(lf);
            const QVector<deck::TextPiece> pieces = deck::textPieces(*story, -1, -1, build);
            QVERIFY(pieces.size() >= 3);
            LayoutCache cache;
            auto leftmost = [&](const deck::States &states) {
                const QImage img = paintedSlide(d.get(), &cache, 0, [&](PaintContext &ctx) { deck::animate(ctx, *d, states); });
                const QRect box = slide.items[1]->rect.toAlignedRect().intersected(img.rect());
                for (int x = box.left(); x <= box.right(); ++x)
                    for (int y = box.top(); y <= box.bottom(); ++y)
                        if (qGray(img.pixel(x, y)) < 200) return x;
                return 100000;
            };
            auto only = [&](int visibleFrom) {
                deck::TargetState st;
                st.textBuild = build;
                st.pieces = QVector<deck::PieceState>(pieces.size());
                for (int i = 0; i < pieces.size(); ++i) st.pieces[i].visible = i >= visibleFrom;
                deck::States states;
                states.insert(deck::Target{3}, st);
                return states;
            };
            const int whole = leftmost(deck::States());   // the bullet, then the text
            const int bullet = leftmost(only(0));
            const int afterFirst = leftmost(only(1));
            QCOMPARE(bullet, whole);
            QVERIFY2(afterFirst >= whole + 5, qPrintable(QStringLiteral("build %1: %2 %3").arg(build).arg(whole).arg(afterFirst)));   // the bullet is not there yet
        }
    }

    // An object a dim or another effect tints is tinted whatever it is: a picture, a group, a chart (a chart is a picture of a drawing), each a mix of its own
    // colors and the dim color; going back to before the dim (or to another slide and back) has none of it. Fails when off: yes (with no tint, nothing differs).
    void animationTintsPicturesGroupsAndCharts()
    {
        auto d = showDeck(1);
        Page &slide = *d->pages[0];
        numberShowShapes(slide);
        auto pic = std::make_shared<PictureItem>();
        QImage red(8, 8, QImage::Format_RGB32);
        red.fill(QColor(200, 0, 0));
        QByteArray png;
        QBuffer buf(&png);
        buf.open(QIODevice::WriteOnly);
        red.save(&buf, "PNG");
        pic->imageId = d->addImage(png, QStringLiteral("png"));
        pic->rect = QRectF(40, 300, 100, 80);
        pic->imgRect = QRectF(QPointF(0, 0), pic->rect.size());
        pic->sourceId = 20;
        auto inner = std::make_shared<ShapeItem>();
        inner->rect = QRectF(200, 300, 100, 80);
        inner->fill = Fill::solid(ColorRef::rgb(QColor(200, 0, 0)));
        auto group = std::make_shared<GroupItem>();
        group->children.push_back(inner);
        group->syncRect();
        group->sourceId = 21;
        auto chart = jp::makeChartObject(*d, office::sheet::ChartForm::Column, office::sheet::sampleChartData(), QRectF(400, 280, 300, 220));
        chart->sourceId = 22;
        slide.items.push_back(pic);
        slide.items.push_back(group);
        slide.items.push_back(chart);
        const QString blue = ColorRef::rgb(QColor(0, 0, 200)).toString();
        // Each is dimmed by the click after the one that brings it in.
        deck::AnimSequence seq;
        for (const int id : {20, 21, 22}) {
            deck::Anim a = deck::makeAnim(QStringLiteral("entr.fade"), id);
            a.after = deck::AfterEffect::Dim;
            a.dimColor = blue;
            seq.add(a);
        }
        seq.add(deck::makeAnim(QStringLiteral("emph.spin"), 3));
        deck::setAnimations(*d, slide, seq);
        const deck::Timeline tl = deck::playableTimeline(*d, slide);
        const deck::Geometry g = deck::geometryOf(*d, slide);
        LayoutCache cache;
        auto frame = [&](int done) {
            const deck::States states = deck::statesAt(tl, g, done, -1);
            return paintedSlide(d.get(), &cache, 0, [&](PaintContext &ctx) { deck::animate(ctx, *d, states); });
        };
        // Each is brought in by its click, and dimmed by the click after: the picture's step is 1, the group's 2, the chart's 3, and the spin is 4.
        auto dimmedAt = [&](const QImage &img, int x, int y) {
            const QColor c = img.pixelColor(x, y);
            return qAbs(c.red() - qRound(200 * 0.3)) <= 3 && qAbs(c.blue() - qRound(200 * 0.7)) <= 3;
        };
        const QImage one = frame(1), two = frame(2), three = frame(3), four = frame(4);
        QCOMPARE(one.pixelColor(90, 340), QColor(200, 0, 0));
        QVERIFY(dimmedAt(two, 90, 340));                     // the picture, dimmed by the click that brings the group
        QCOMPARE(two.pixelColor(250, 340), QColor(200, 0, 0));
        QVERIFY(dimmedAt(three, 250, 340));                  // the group
        QVERIFY(three.copy(400, 280, 300, 220) != two.copy(400, 280, 300, 220));   // (the chart is in)
        QVERIFY(three.copy(400, 280, 300, 220) != four.copy(400, 280, 300, 220));  // the chart, dimmed by the spin's click
        // The chart's own colors are mixed with the dim color, not replaced by it: the dimmed chart is still a picture of columns.
        const QImage tinted = four.copy(400, 280, 300, 220);
        QSet<QRgb> colors;
        for (int y = 0; y < tinted.height(); ++y)
            for (int x = 0; x < tinted.width(); ++x) colors.insert(tinted.pixel(x, y));
        QVERIFY(colors.size() > 3);
        // Back before the dim: as it was, every time through.
        QCOMPARE(frame(1), one);
        QCOMPARE(frame(3), three);
        QCOMPARE(frame(0).pixelColor(90, 340), QColor(Qt::white));
        QCOMPARE(frame(4), four);
    }

    // The pane's preview and the show draw one frame the same way: a dim after the next click, and a text by letter partway.
    // Fails when off: yes (with the show's frame left without the tint, or the pane's without the pieces, they differ).
    void animationPreviewEqualsTheShow()
    {
        auto d = showDeck(1);
        Page &slide = *d->pages[0];
        numberShowShapes(slide);
        d->storyDoc(static_cast<TextItem *>(slide.items[1].get())->storyId)->setPlainText(QStringLiteral("alpha beta gamma delta"));
        deck::AnimSequence seq;
        deck::Anim a = deck::makeAnim(QStringLiteral("entr.fade"), 2);
        a.after = deck::AfterEffect::Dim;
        a.dimColor = ColorRef::rgb(QColor(0x33, 0x66, 0x99)).toString();
        deck::Anim b = deck::makeAnim(QStringLiteral("entr.fade"), 3);
        b.duration = 1000;
        b.textBuild = deck::TextBuild::ByLetter;
        b.textDelay = 20;
        seq.add(a);
        seq.add(b);
        deck::setAnimations(*d, slide, seq);
        const QSize size(640, 360);
        LayoutCache showCache, paneCache;
        SlideShow show(d.get(), &showCache, 0);
        const deck::Timeline tl = deck::playableTimeline(*d, slide);
        const deck::Geometry g = deck::geometryOf(*d, slide);
        for (const double ms : {600.0, -1.0}) {
            // The second step, partway (the first shape is dimmed by its click), and when it is over.
            const int done = ms >= 0 ? 1 : 2;
            const deck::States states = deck::statesAt(tl, g, done, ms);
            QCOMPARE(states.value(deck::Target{2}).tint, ColorRef::rgb(QColor(0x33, 0x66, 0x99)).toString());
            if (ms >= 0) QVERIFY(!states.value(deck::Target{3}).pieces.isEmpty());
            const QImage pane = renderSlideImage(d.get(), &paneCache, 0, size, 1.0, Qt::white, &states);
            QCOMPARE(show.renderView(SlideShow::View{0, done}, ms, size, 1.0, Qt::white), pane);
        }
    }

    // The files for the check against the reference program, when JO_EVIDENCE_DIR names a folder: a presentation saved by the app with two dims, and one with
    // text by word and by letter, to be opened there.
    void animationEvidenceFiles()
    {
        const QString folder = qEnvironmentVariable("JO_EVIDENCE_DIR");
        if (folder.isEmpty()) QSKIP("JO_EVIDENCE_DIR is not set");
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        w.setNotifier([](const QString &, const QString &) {});
        Document *doc = w.editor()->doc();
        Page &page = *doc->pages[0];
        numberShowShapes(page);
        doc->storyDoc(static_cast<TextItem *>(page.items[0].get())->storyId)->setPlainText(QStringLiteral("Dim to red"));
        doc->storyDoc(static_cast<TextItem *>(page.items[1].get())->storyId)->setPlainText(QStringLiteral("Dim to a theme color"));
        deck::AnimSequence seq;
        deck::Anim a = deck::makeAnim(QStringLiteral("entr.fade"), 2);
        a.after = deck::AfterEffect::Dim;
        a.dimColor = ColorRef::rgb(QColor(255, 0, 0)).toString();
        deck::Anim b = deck::makeAnim(QStringLiteral("entr.fade"), 3);
        b.after = deck::AfterEffect::Dim;
        b.dimColor = ColorRef::scheme(Accent1).toString();
        seq.add(a);
        seq.add(b);
        deck::setAnimations(*doc, page, seq);
        QVERIFY(w.saveTo(QDir(folder).filePath(QStringLiteral("ours-dim.pptx"))));
        seq = deck::AnimSequence();
        a = deck::makeAnim(QStringLiteral("entr.fade"), 2);
        a.textBuild = deck::TextBuild::ByWord;
        a.textDelay = 20;
        b = deck::makeAnim(QStringLiteral("entr.fade"), 3);
        b.textBuild = deck::TextBuild::ByLetter;
        b.textDelay = 10;
        seq.add(a);
        seq.add(b);
        deck::setAnimations(*doc, page, seq);
        QVERIFY(w.saveTo(QDir(folder).filePath(QStringLiteral("ours-text.pptx"))));
    }

    // The box with a dim chosen and the picture of the slide after the dim, when JO_SHOT_DIR names a folder.
    void animationDimScreenshots()
    {
        const QString folder = qEnvironmentVariable("JO_SHOT_DIR");
        if (folder.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        auto d = showDeck(1);
        Page &slide = *d->pages[0];
        numberShowShapes(slide);
        auto box = std::make_shared<ShapeItem>();
        box->rect = QRectF(600, 380, 120, 80);
        box->fill = Fill::solid(ColorRef::rgb(QColor(200, 60, 40)));
        box->sourceId = 7;
        slide.items.push_back(box);
        deck::Anim a = deck::makeAnim(QStringLiteral("entr.fade"), 7);
        a.after = deck::AfterEffect::Dim;
        a.dimColor = ColorRef::rgb(QColor(0x33, 0x66, 0x99)).toString();
        deck::AnimSequence seq;
        seq.add(a);
        seq.add(deck::makeAnim(QStringLiteral("emph.spin"), 3));   // (the dim comes at the next click)
        deck::setAnimations(*d, slide, seq);
        AnimationOptionsDialog dlg(a, false, AnimationOptionsDialog::EffectTab, nullptr, d->colors);
        dlg.show();
        QVERIFY(dlg.grab().save(QDir(folder).filePath(QStringLiteral("dim-options.png"))));
        const deck::Timeline tl = deck::playableTimeline(slide);
        const deck::States states = deck::statesAt(tl, deck::geometryOf(*d, slide), 2, -1);
        LayoutCache cache;
        const QImage img = paintedSlide(d.get(), &cache, 0, [&](PaintContext &ctx) { deck::animate(ctx, *d, states); });
        QVERIFY(img.save(QDir(folder).filePath(QStringLiteral("dim-slide.png"))));
    }

    // The Text Animation tab and the slide partway through a title played by word, when JO_SHOT_DIR names a folder.
    void animationTextScreenshots()
    {
        const QString folder = qEnvironmentVariable("JO_SHOT_DIR");
        if (folder.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        auto d = showDeck(1);
        Page &slide = *d->pages[0];
        numberShowShapes(slide);
        d->storyDoc(static_cast<TextItem *>(slide.items[0].get())->storyId)->setPlainText(QStringLiteral("Animate this title word by word"));
        deck::Anim a = deck::makeAnim(QStringLiteral("entr.fade"), 2);
        a.duration = 1000;
        a.textBuild = deck::TextBuild::ByWord;
        a.textDelay = 40;
        deck::AnimSequence seq;
        seq.add(a);
        deck::setAnimations(*d, slide, seq);
        AnimationOptionsDialog dlg(a, true, AnimationOptionsDialog::TextTab, nullptr, d->colors);
        dlg.show();
        QVERIFY(dlg.grab().save(QDir(folder).filePath(QStringLiteral("text-options.png"))));
        const deck::Timeline tl = deck::playableTimeline(*d, slide);
        const deck::States states = deck::statesAt(tl, deck::geometryOf(*d, slide), 0, 700);
        LayoutCache cache;
        const QImage img = paintedSlide(d.get(), &cache, 0, [&](PaintContext &ctx) { deck::animate(ctx, *d, states); });
        QVERIFY(img.save(QDir(folder).filePath(QStringLiteral("text-by-word.png"))));
    }

    // The app's own save and open: a dim is kept in .pptx (the same dim after the open), and .odp, which has no place for it, tells the person.
    // Fails when off: yes (with the dim not written, the open has none).
    void windowDimSurvivesSaveAndOpen()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString blue = ColorRef::rgb(QColor(0x33, 0x66, 0x99)).toString();
        for (const char *ext : {"pptx", "odp"}) {
            DeckWindow w;
            w.resize(1200, 800);
            w.show();
            Editor *ed = w.editor();
            triggerSlide(ed, animTiming(animSteps({animFadeIn(10, 500)})));
            Page &page = *ed->doc()->pages[0];
            deck::AnimSequence seq = deck::readAnimations(page, ed->doc());
            QCOMPARE(int(seq.effects.size()), 1);
            seq.effects[0].after = deck::AfterEffect::Dim;
            seq.effects[0].dimColor = blue;
            deck::setAnimations(*ed->doc(), page, seq);
            w.setNotifier([](const QString &, const QString &) {});   // (a save that leaves something out tells the person in a box)
            const QString path = dir.filePath(QStringLiteral("dim.") + QLatin1String(ext));
            QVERIFY2(w.saveTo(path), ext);
            if (QLatin1String(ext) == QLatin1String("odp")) {
                // What the save tells the person (Check Compatibility lists it).
                QString exportError;
                QStringList told;
                QVERIFY(!deck::exportOdp(*ed->doc(), false, &exportError, &told).isEmpty());
                QVERIFY2(told.join(QString()).contains(QStringLiteral("dimmed to after its effect has no match")), qPrintable(told.join(QLatin1Char('|'))));
                QFile file(path);
                QVERIFY(file.open(QIODevice::ReadOnly));
                QMap<QString, QByteArray> zip;
                QString err;
                QVERIFY2(readZip(file.readAll(), zip, &err), qPrintable(err));
                // The effect itself is still written (a dim left out does not take the effect with it).
                QVERIFY(QString::fromUtf8(zip.value(QStringLiteral("content.xml"))).contains(QStringLiteral("presentation:preset-class=\"entrance\"")));
                continue;
            }
            DeckWindow second;
            QVERIFY2(second.openFile(path), ext);
            const deck::AnimSequence opened = deck::readAnimations(*second.editor()->doc()->pages[0], second.editor()->doc());
            QCOMPARE(int(opened.effects.size()), 1);
            QVERIFY(!opened.effects[0].custom());
            QCOMPARE(opened.effects[0].after, deck::AfterEffect::Dim);
            QCOMPARE(opened.effects[0].dimColor, blue);
        }
    }

    // ---- the sound of an effect ----

    // A small sound file the show can be given (a tenth of a second of a tone).
    static QByteArray soundWav(int hz = 440)
    {
        auto le32 = [](quint32 v) { return QByteArray(reinterpret_cast<const char *>(&v), 4); };
        auto le16 = [](quint16 v) { return QByteArray(reinterpret_cast<const char *>(&v), 2); };
        QByteArray pcm;
        for (int i = 0; i < 800; ++i) pcm += le16(quint16(qint16(8000 * std::sin(2 * M_PI * hz * i / 8000.0))));
        const QByteArray fmt = le16(1) + le16(1) + le32(8000) + le32(16000) + le16(2) + le16(16);
        return "RIFF" + le32(quint32(4 + 8 + fmt.size() + 8 + pcm.size())) + "WAVE" + "fmt " + le32(quint32(fmt.size())) + fmt + "data" + le32(quint32(pcm.size())) + pcm;
    }

    // What the reference program writes inside an effect for its sound (read from a file it made): the sound begins with the effect and stops with the slide.
    static QString soundNode(const QString &mediaId, const QString &name = QStringLiteral("tone.wav"))
    {
        return animXml("<p:audio><p:cMediaNode><p:cTn display='0' masterRel='sameClick'><p:stCondLst><p:cond evt='begin' delay='0'><p:tn val='5'/></p:cond></p:stCondLst><p:endCondLst><p:cond evt='onStopAudio' delay='0'><p:tgtEl><p:sldTgt/></p:tgtEl></p:cond></p:endCondLst></p:cTn>"
                       "<p:tgtEl><p:sndTgt r:embed='media:%1' name='%2'/></p:tgtEl></p:cMediaNode></p:audio>").arg(mediaId, name);
    }
    static QString stopNode()
    {
        return animXml("<p:cmd type='evt' cmd='onstopaudio'><p:cBhvr><p:cTn display='0' masterRel='sameClick'><p:stCondLst><p:cond evt='begin' delay='0'><p:tn val='5'/></p:cond></p:stCondLst></p:cTn><p:tgtEl><p:sldTgt/></p:tgtEl></p:cBhvr></p:cmd>");
    }
    static QString dimNode(int spid)
    {
        return animXml("<p:animClr clrSpc='rgb' dir='cw'><p:cBhvr override='childStyle'><p:cTn dur='1' fill='hold' display='0' masterRel='nextClick' afterEffect='1'/><p:tgtEl><p:spTgt spid='%1'/></p:tgtEl>"
                       "<p:attrNameLst><p:attrName>ppt_c</p:attrName></p:attrNameLst></p:cBhvr><p:to><a:srgbClr val='FF0000'/></p:to></p:animClr>").arg(spid);
    }
    // An effect with `sub` among what it does when it starts and ends (its p:subTnLst).
    static QString withSub(QString effect, const QString &sub)
    {
        effect.insert(effect.lastIndexOf(QStringLiteral("</p:cTn></p:par>")), QStringLiteral("<p:subTnLst>") + sub + QStringLiteral("</p:subTnLst>"));
        return effect;
    }
    static QString namespacesForSounds(QString timing)
    {
        return timing.replace(QStringLiteral("<p:timing "), QStringLiteral("<p:timing xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "));
    }

    // What the reference program itself writes for the sound of an effect (a sound from a file, "Stop Previous Sound", and either with a dim or a hide after it):
    // read as an editable effect with its sound, and written again as the same markup (the sound first, then what comes after). Fails when off: yes (with the
    // reader or the writer left out, each of these effects is kept as written and has no sound, or is written with none).
    void animationReadsTheReferenceSound()
    {
        auto d = showDeck(1);
        Page &slide = *d->pages[0];
        numberShowShapes(slide);
        const QString id = d->addMedia(soundWav(), QStringLiteral("audio/wav"), QStringLiteral("wav"));
        const QString hide = animXml("<p:set><p:cBhvr override='childStyle'><p:cTn dur='1' fill='hold' display='0' masterRel='nextClick' afterEffect='1'/><p:tgtEl><p:spTgt spid='3'/></p:tgtEl>"
                                     "<p:attrNameLst><p:attrName>style.visibility</p:attrName></p:attrNameLst></p:cBhvr><p:to><p:strVal val='hidden'/></p:to></p:set>");
        const QString timing = namespacesForSounds(animTiming(animSteps({withSub(animAppear(2, "clickEffect"), soundNode(id)), withSub(animAppear(3, "clickEffect"), stopNode()),
                                                                          withSub(animAppear(2, "clickEffect"), soundNode(id) + dimNode(2)), withSub(animAppear(3, "clickEffect"), stopNode() + hide)})));
        slide.props[QStringLiteral("timingXml")] = timing;
        const deck::AnimSequence seq = deck::readAnimations(slide);
        QCOMPARE(int(seq.effects.size()), 4);
        for (const deck::Anim &a : seq.effects) QVERIFY(!a.custom());
        QCOMPARE(seq.effects[0].sound, deck::SoundKind::File);
        QCOMPARE(seq.effects[0].soundMedia, id);
        QCOMPARE(seq.effects[0].soundName, QStringLiteral("tone.wav"));
        QCOMPARE(seq.effects[1].sound, deck::SoundKind::StopPrevious);
        QCOMPARE(seq.effects[2].sound, deck::SoundKind::File);
        QCOMPARE(seq.effects[2].after, deck::AfterEffect::Dim);
        QCOMPARE(seq.effects[3].sound, deck::SoundKind::StopPrevious);
        QCOMPARE(seq.effects[3].after, deck::AfterEffect::HideOnNextClick);
        // Played as the show reads it: the same sounds, at the effect's start.
        const deck::Timeline tl = deck::playableTimeline(slide);
        QCOMPARE(tl.steps[0].effects[0].sound, deck::SoundKind::File);
        QCOMPARE(tl.steps[0].effects[0].soundMedia, id);
        QCOMPARE(tl.steps[1].effects[0].sound, deck::SoundKind::StopPrevious);
        // Written again: the reference's form, each sound beginning with its own effect, and the sound before the dim or the hide.
        deck::setAnimations(*d, slide, seq);
        const QString written = slide.props.value(QStringLiteral("timingXml")).toString();
        static const QRegularExpression ownNode(QStringLiteral("<p:cTn id=\"(\\d+)\" presetID=\"1\"[^>]*>.*?<p:subTnLst><p:audio><p:cMediaNode><p:cTn display=\"0\" masterRel=\"sameClick\"><p:stCondLst><p:cond evt=\"begin\" delay=\"0\"><p:tn val=\"(\\d+)\"/>"),
                                                QRegularExpression::DotMatchesEverythingOption);
        const QRegularExpressionMatch m = ownNode.match(written);
        QVERIFY2(m.hasMatch(), qPrintable(written));
        QCOMPARE(m.captured(2), m.captured(1));
        QVERIFY(written.contains(QStringLiteral("</p:cTn><p:tgtEl><p:sndTgt r:embed=\"media:") + id + QStringLiteral("\" name=\"tone.wav\"/></p:tgtEl></p:cMediaNode></p:audio><p:animClr clrSpc=\"rgb\"")));
        QVERIFY(written.contains(QStringLiteral("<p:subTnLst><p:cmd type=\"evt\" cmd=\"onstopaudio\"><p:cBhvr><p:cTn display=\"0\" masterRel=\"sameClick\"><p:stCondLst><p:cond evt=\"begin\" delay=\"0\"><p:tn val=\"")));
        QVERIFY(written.contains(QStringLiteral("</p:cmd><p:set><p:cBhvr override=\"childStyle\">")));
        QVERIFY(written.contains(QStringLiteral("xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"")));
        // And read again, the same effects.
        const deck::AnimSequence again = deck::readAnimations(slide);
        QCOMPARE(int(again.effects.size()), 4);
        for (int i = 0; i < 4; ++i) {
            QVERIFY(!again.effects[i].custom());
            QCOMPARE(again.effects[i].sound, seq.effects[i].sound);
            QCOMPARE(again.effects[i].soundMedia, seq.effects[i].soundMedia);
            QCOMPARE(again.effects[i].soundName, seq.effects[i].soundName);
            QCOMPARE(again.effects[i].after, seq.effects[i].after);
            QCOMPARE(again.effects[i].dimColor, seq.effects[i].dimColor);
        }
    }

    // The sounds that begin in a stretch of a step: after `from` and not after `to`; each effect's own, in the order the effects have.
    // Fails when off: yes (with the cues not counted, a sound begins twice or never).
    void animationSoundCuesBeginOnce()
    {
        deck::Step step;
        auto effect = [](double begin, deck::SoundKind kind, const QString &media) {
            deck::Effect e;
            e.begin = begin;
            e.sound = kind;
            e.soundMedia = media;
            return e;
        };
        step.effects = {effect(0, deck::SoundKind::File, QStringLiteral("a")), effect(700, deck::SoundKind::StopPrevious, QString()), effect(1200, deck::SoundKind::File, QStringLiteral("b")),
                        effect(1300, deck::SoundKind::None, QString()), effect(1400, deck::SoundKind::File, QString())};
        QCOMPARE(deck::soundCuesBetween(step, -1, 0), QVector<deck::SoundCue>({{deck::SoundKind::File, QStringLiteral("a"), 0}}));
        QVERIFY(deck::soundCuesBetween(step, 0, 699).isEmpty());
        QCOMPARE(deck::soundCuesBetween(step, 0, 700), QVector<deck::SoundCue>({{deck::SoundKind::StopPrevious, QString(), 700}}));
        QCOMPARE(deck::soundCuesBetween(step, 700, 5000), QVector<deck::SoundCue>({{deck::SoundKind::File, QStringLiteral("b"), 1200}}));   // none for no sound, none for a sound with no file
        QCOMPARE(int(deck::soundCuesBetween(step, -1, 5000).size()), 3);
        QVERIFY(deck::soundCuesBetween(step, 5000, 9000).isEmpty());
    }

    // The show starts each sound once, when its effect does, and stops them all when "Stop Previous Sound" comes and when the show moves on; a slide without a
    // sound asks the output for nothing. Fails when off: yes (with the sounds not started in the show, the output is asked for nothing).
    void showPlaysTheSoundsOfEffects()
    {
        auto d = showDeck(1);
        Page &slide = *d->pages[0];
        numberShowShapes(slide);
        const QString one = d->addMedia(soundWav(440), QStringLiteral("audio/wav"), QStringLiteral("wav"));
        const QString two = d->addMedia(soundWav(660), QStringLiteral("audio/wav"), QStringLiteral("wav"));
        slide.props[QStringLiteral("timingXml")] = namespacesForSounds(animTiming(animStep({animGroup(0, {withSub(animFadeIn(2, 500), soundNode(one))}),
                                                                                           animGroup(700, {withSub(animFadeIn(3, 500, "afterEffect", 100), stopNode())}),
                                                                                           animGroup(1500, {withSub(animFadeIn(2, 500, "afterEffect", 100), soundNode(two))})})));
        LayoutCache cache;
        SlideShow show(d.get(), &cache, 0);
        show.resize(640, 360);
        QVector<EffectSounds::Request> asked;
        show.effectSounds()->setOutput([&asked](const EffectSounds::Request &r) { asked.push_back(r); });
        show.next();
        QVERIFY(show.isPlayingStep());
        // The step's time is the test's: the sound of the first effect has begun with it.
        QVERIFY(!asked.isEmpty());
        QCOMPARE(asked[0].kind, EffectSounds::Request::Kind::Play);
        QCOMPARE(asked[0].media, one);
        QCOMPARE(asked[0].bytes, d->media.value(one).bytes);
        QCOMPARE(asked[0].extension, QStringLiteral("wav"));
        show.playStepTo(10000);
        show.playStepTo(10000);
        QVERIFY(!show.isPlayingStep());
        QCOMPARE(int(asked.size()), 3);
        QCOMPARE(asked[1].kind, EffectSounds::Request::Kind::StopAll);
        QCOMPARE(asked[2].kind, EffectSounds::Request::Kind::Play);
        QCOMPARE(asked[2].media, two);
        // The show moves on (past its last slide): what plays stops.
        show.next();
        QCOMPARE(asked.last().kind, EffectSounds::Request::Kind::StopAll);

        // No sound in the effects: nothing is asked for while the show plays them.
        slide.props[QStringLiteral("timingXml")] = animTiming(animSteps({animFadeIn(2, 500)}));
        SlideShow quiet(d.get(), &cache, 0);
        quiet.resize(640, 360);
        int quietAsked = 0;
        quiet.effectSounds()->setOutput([&quietAsked](const EffectSounds::Request &r) { quietAsked += r.kind == EffectSounds::Request::Kind::Play ? 1 : 0; });
        quiet.next();
        quiet.playStepTo(10000);
        QCOMPARE(quietAsked, 0);
        QCOMPARE(quiet.effectSounds()->playing(), 0);
    }

    // The pane's Play preview starts the sounds as the show does: each once, at its effect's start. Fails when off: yes (with the preview's sounds off, nothing is asked).
    void previewPlaysTheSoundsOfEffects()
    {
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        const QString one = ed->doc()->addMedia(soundWav(440), QStringLiteral("audio/wav"), QStringLiteral("wav"));
        triggerSlide(ed, namespacesForSounds(animTiming(animStep({animGroup(0, {withSub(animFadeIn(10, 500), soundNode(one))}), animGroup(700, {withSub(animFadeIn(11, 500, "afterEffect", 100), stopNode())})}))));
        AnimationPreview preview(ed->doc(), &ed->cache(), w.centralWidget());
        QVector<EffectSounds::Request> asked;
        preview.effectSounds()->setOutput([&asked](const EffectSounds::Request &r) { asked.push_back(r); });
        QVERIFY(preview.play(0, QRect(0, 0, 320, 180)));
        preview.playTo(0);
        preview.playTo(0);
        int plays = 0, stops = 0;
        for (const EffectSounds::Request &r : std::as_const(asked)) {
            plays += r.kind == EffectSounds::Request::Kind::Play ? 1 : 0;
            stops += r.kind == EffectSounds::Request::Kind::StopAll ? 1 : 0;
        }
        const int stopsAtStart = stops;   // (a preview begins with nothing playing)
        QCOMPARE(plays, 1);
        preview.playTo(900);
        preview.playTo(900);
        stops = 0;
        for (const EffectSounds::Request &r : std::as_const(asked)) stops += r.kind == EffectSounds::Request::Kind::StopAll ? 1 : 0;
        QCOMPARE(stops, stopsAtStart + 1);
        const auto firstPlay = std::find_if(asked.cbegin(), asked.cend(), [](const EffectSounds::Request &r) { return r.kind == EffectSounds::Request::Kind::Play; });
        QVERIFY(firstPlay != asked.cend());
        QCOMPARE(firstPlay->media, one);
        preview.cancel();
    }

    // The Effect Options box: No Sound, Stop Previous Sound, the sound the effect has, and Other Sound… with the file picked as the window keeps it. Fails when off:
    // yes (with the row left out, the box has no sound to give back).
    void effectOptionsHasASoundRow()
    {
        deck::Anim a = deck::makeAnim(QStringLiteral("entr.dissolve"), 4);
        AnimationOptionsDialog dlg(a, true, AnimationOptionsDialog::EffectTab);
        auto *sound = dlg.findChild<QComboBox *>(QStringLiteral("animSound"));
        QVERIFY(sound);
        QStringList items;
        for (int i = 0; i < sound->count(); ++i) items << sound->itemText(i);
        QCOMPARE(items, QStringList({QStringLiteral("No Sound"), QStringLiteral("Stop Previous Sound"), QStringLiteral("Other Sound…")}));
        QCOMPARE(dlg.result().sound, deck::SoundKind::None);
        sound->setCurrentIndex(1);
        QCOMPARE(dlg.result().sound, deck::SoundKind::StopPrevious);
        // Other Sound… asks the chooser, which fills in the sound; the box then lists it by its file name.
        int asked = 0;
        dlg.setSoundChooser([&asked](deck::Anim *anim) {
            ++asked;
            anim->sound = deck::SoundKind::File;
            anim->soundMedia = QStringLiteral("media7");
            anim->soundName = QStringLiteral("chime.wav");
            return true;
        });
        Q_EMIT sound->activated(sound->count() - 1);
        QCOMPARE(asked, 1);
        QCOMPARE(dlg.result().sound, deck::SoundKind::File);
        QCOMPARE(dlg.result().soundMedia, QStringLiteral("media7"));
        QCOMPARE(dlg.result().soundName, QStringLiteral("chime.wav"));
        QCOMPARE(sound->currentText(), QStringLiteral("chime.wav"));
        // A chooser that picks nothing leaves the entry before it.
        dlg.setSoundChooser([](deck::Anim *) { return false; });
        sound->setCurrentIndex(sound->count() - 1);
        Q_EMIT sound->activated(sound->count() - 1);
        QCOMPARE(dlg.result().sound, deck::SoundKind::File);
        sound->setCurrentIndex(0);
        QCOMPARE(dlg.result().sound, deck::SoundKind::None);
        QVERIFY(dlg.result().soundMedia.isEmpty());
        // An effect that has a sound shows it picked.
        a.sound = deck::SoundKind::File;
        a.soundMedia = QStringLiteral("media7");
        a.soundName = QStringLiteral("chime.wav");
        AnimationOptionsDialog again(a, true, AnimationOptionsDialog::EffectTab);
        auto *shown = again.findChild<QComboBox *>(QStringLiteral("animSound"));
        QCOMPARE(shown->currentText(), QStringLiteral("chime.wav"));
        QCOMPARE(again.result().soundMedia, QStringLiteral("media7"));
    }

    // A sound is picked through the window: the file is checked and kept among the presentation's media (one copy for the same file twice), and refused when it
    // is not a sound or is larger than the most (32 MB, counted as it is read). Fails when off: yes (with no limit the large file is kept).
    void windowKeepsTheSoundOfAnEffect()
    {
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        w.setNotifier([](const QString &, const QString &) {});
        QTimer closer;   // the message boxes, closed as they come
        closer.setInterval(10);
        QObject::connect(&closer, &QTimer::timeout, &closer, [] {
            if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) box->close();
        });
        closer.start();
        auto write = [&](const QString &name, const QByteArray &bytes) {
            QFile f(dir.filePath(name));
            [&] { QVERIFY(f.open(QIODevice::WriteOnly)); }();
            f.write(bytes);
            return f.fileName();
        };
        Document *doc = w.editor()->doc();
        const qsizetype before = doc->media.size();
        deck::Anim a = deck::makeAnim(QStringLiteral("entr.dissolve"), 4);
        const QString good = write(QStringLiteral("tone.wav"), soundWav());
        QVERIFY(w.chooseEffectSound(&a, good));
        QCOMPARE(a.sound, deck::SoundKind::File);
        QCOMPARE(a.soundName, QStringLiteral("tone.wav"));
        QCOMPARE(doc->media.value(a.soundMedia).bytes, soundWav());
        QCOMPARE(doc->media.size(), before + 1);
        deck::Anim b = deck::makeAnim(QStringLiteral("entr.dissolve"), 5);
        QVERIFY(w.chooseEffectSound(&b, write(QStringLiteral("copy.wav"), soundWav())));
        QCOMPARE(b.soundMedia, a.soundMedia);
        QCOMPARE(doc->media.size(), before + 1);
        // Not a sound, and not a file that can be read as one.
        deck::Anim c = deck::makeAnim(QStringLiteral("entr.dissolve"), 6);
        QVERIFY(!w.chooseEffectSound(&c, write(QStringLiteral("notes.txt"), "words")));
        QVERIFY(!w.chooseEffectSound(&c, write(QStringLiteral("empty.wav"), QByteArray())));
        QVERIFY(!w.chooseEffectSound(&c, write(QStringLiteral("text.wav"), "#EXTM3U\nhttp://example.test/a.mp3\n")));
        QCOMPARE(c.sound, deck::SoundKind::None);
        // One byte past the most is refused as it is read: nothing is kept.
        QByteArray big = soundWav();
        big.resize(int(deck::kMaxEffectSoundBytes) + 1);
        QVERIFY(!w.chooseEffectSound(&c, write(QStringLiteral("big.wav"), big)));
        QCOMPARE(c.sound, deck::SoundKind::None);
        QCOMPARE(doc->media.size(), before + 1);
        big.resize(int(deck::kMaxEffectSoundBytes));
        QVERIFY(w.chooseEffectSound(&c, write(QStringLiteral("limit.wav"), big)));
        QCOMPARE(doc->media.size(), before + 2);
    }

    // ---- custom effects in an .odp ----

    static QString customAnim(int spid, const char *attribute, const char *from, const char *to, int delay, int ms)
    {
        return animXml("<p:anim calcmode='lin' valueType='num'><p:cBhvr><p:cTn id='%1' dur='%2' fill='hold'><p:stCondLst><p:cond delay='%3'/></p:stCondLst></p:cTn>%4<p:attrNameLst><p:attrName>%5</p:attrName></p:attrNameLst></p:cBhvr>"
                       "<p:tavLst><p:tav tm='0'><p:val><p:strVal val='%6'/></p:val></p:tav><p:tav tm='100000'><p:val><p:strVal val='%7'/></p:val></p:tav></p:tavLst></p:anim>")
            .arg(animId()).arg(ms).arg(delay).arg(animTarget(spid), QString::fromLatin1(attribute), QString::fromLatin1(from), QString::fromLatin1(to));
    }
    static QString customScale(int spid, int percent, int ms)
    {
        return animXml("<p:animScale><p:cBhvr><p:cTn id='%1' dur='%2' fill='hold'/>%3</p:cBhvr><p:by x='%4' y='%4'/></p:animScale>").arg(animId()).arg(ms).arg(animTarget(spid)).arg(percent * 1000);
    }
    static QString customRotate(int spid, int degrees, int ms)
    {
        return animXml("<p:animRot by='%4'><p:cBhvr><p:cTn id='%1' dur='%2' fill='hold'/>%3</p:cBhvr></p:animRot>").arg(animId()).arg(ms).arg(animTarget(spid)).arg(degrees * 60000);
    }
    // An effect with a preset number no kind here has (a custom one), with `attrs` more on its node and `iterate` after its start.
    static QString customNode(const char *cls, const char *nodeType, int delay, const QString &attrs, const QString &iterate, const QStringList &behaviors)
    {
        return animXml("<p:par><p:cTn id='%1' presetID='99' presetClass='%2' presetSubtype='0' fill='hold'%3 nodeType='%4'><p:stCondLst><p:cond delay='%5'/></p:stCondLst>%6<p:childTnLst>%7</p:childTnLst></p:cTn></p:par>")
            .arg(animId()).arg(QString::fromLatin1(cls), attrs, QString::fromLatin1(nodeType)).arg(delay).arg(iterate, behaviors.join(QString()));
    }

    // What the timeline plays, as lines that do not depend on the numbers the shapes were given: each effect and each of its behaviors.
    static QStringList playedLines(const Page &page)
    {
        QHash<int, QString> names;
        for (const ItemPtr &it : page.items) names.insert(it->sourceId, it->name);
        const deck::Timeline tl = deck::timelineOf(page);
        QStringList out;
        auto number = [](double v) { return QString::number(std::round(v * 1000) / 1000); };
        for (int s = 0; s < tl.steps.size(); ++s)
            for (const deck::Effect &e : tl.steps[s].effects) {
                if (e.implied) continue;
                out << QStringLiteral("step %1 class %2 start %3 begin %4 repeat %5 remove %6 hide %7 iterate %8 pct %9 ms %10 sound %11")
                           .arg(s).arg(int(e.cls)).arg(int(e.start)).arg(number(e.begin), number(e.repeat)).arg(e.remove).arg(e.hideOnNextClick).arg(e.iterate).arg(number(e.iteratePct)).arg(number(e.iterateMs)).arg(int(e.sound));
                for (const deck::Behavior &b : e.behaviors) {
                    QStringList keys;
                    for (const deck::Keyframe &k : b.keys) keys << number(k.at) + QLatin1Char('=') + k.value;
                    out << QStringLiteral("  kind %1 on %2 [%3-%4] begin %5 dur %6 hold %7 accel %8 decel %9 rev %10 attr %11 to %12 from %13 by %14 keys %15 filter %16 entering %17 scale %18,%19-%20,%21 rotate %22-%23")
                               .arg(int(b.kind)).arg(names.value(b.target.shape), QString::number(b.target.firstParagraph), QString::number(b.target.lastParagraph), number(b.timing.begin), number(b.timing.duration))
                               .arg(b.timing.hold).arg(number(b.timing.accel), number(b.timing.decel)).arg(b.timing.autoReverse).arg(b.attribute, b.to, b.from, b.by, keys.join(QLatin1Char(';')), b.filter)
                               .arg(b.entering).arg(number(b.scaleFrom.x()), number(b.scaleFrom.y()), number(b.scaleTo.x()), number(b.scaleTo.y())).arg(number(b.rotateFrom), number(b.rotateTo));
                }
            }
        return out;
    }

    // Effects of kinds with no standard form (an entrance that moves in while it wipes, an emphasis that grows and turns, an exit that fades and slides) and text by word
    // by a time of its own, saved as an .odp through the window and opened again: each plays the same (its start, order, delay, and every part), and nothing is said to be left out.
    // Fails when off: yes (with the reader leaving the effects out, the open has no effects).
    void windowCustomEffectsSurviveOdpSaveAndOpen()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        Editor *ed = w.editor();
        const QString timing = animTiming(
            animStep({animGroup(0, {customNode("entr", "clickEffect", 0, QString(), animXml("<p:iterate type='wd'><p:tmAbs val='80'/></p:iterate>"),
                                               {animShow(10, true), customAnim(10, "ppt_x", "#ppt_x-#ppt_w", "#ppt_x", 0, 800), animFilter(10, "wipe(left)", true, 800)}),
                                    customNode("emph", "withEffect", 200, animXml(" repeatCount='2000'"), QString(), {customScale(11, 150, 600), customRotate(11, 90, 600)})})}) +
            animStep({animGroup(0, {customNode("exit", "clickEffect", 0, QString(), QString(), {animFilter(12, "fade", false, 500), customAnim(12, "ppt_y", "#ppt_y", "#ppt_y+0.2", 100, 400), animShow(12, false, 500)})})}) +
            animStep({animGroup(0, {customNode("entr", "clickEffect", 0, QString(), QString(), {animShow(11, true), animFilter(11, "fade", true, 300)})}),
                      animGroup(300, {customNode("entr", "afterEffect", 0, QString(), QString(), {animShow(12, true), animFilter(12, "wipe(up)", true, 400)})})}));
        triggerSlide(ed, timing);
        Page &page = *ed->doc()->pages[0];
        const QStringList before = playedLines(page);
        QVERIFY2(before.size() >= 14, qPrintable(before.join(QLatin1Char('\n'))));
        for (const deck::Anim &a : deck::readAnimations(page, ed->doc()).effects) QVERIFY(a.custom());
        w.setNotifier([](const QString &, const QString &) {});
        const QString path = dir.filePath(QStringLiteral("custom.odp"));
        QVERIFY(w.saveTo(path));
        QString exportError;
        QStringList told;
        QVERIFY(!deck::exportOdp(*ed->doc(), false, &exportError, &told).isEmpty());
        QVERIFY2(told.isEmpty(), qPrintable(told.join(QLatin1Char('|'))));
        DeckWindow second;
        QStringList opening;
        second.setNotifier([&opening](const QString &title, const QString &text) { opening << title + QStringLiteral(": ") + text; });
        QVERIFY2(second.openFile(path), "open");
        QVERIFY2(opening.isEmpty(), qPrintable(opening.join(QLatin1Char('|'))));
        const QStringList after = playedLines(*second.editor()->doc()->pages[0]);
        QCOMPARE(after.join(QLatin1Char('\n')), before.join(QLatin1Char('\n')));
        // Saved again from what was read, the same.
        const QString again = dir.filePath(QStringLiteral("again.odp"));
        QVERIFY(second.saveTo(again));
        DeckWindow third;
        QVERIFY(third.openFile(again));
        QCOMPARE(playedLines(*third.editor()->doc()->pages[0]).join(QLatin1Char('\n')), before.join(QLatin1Char('\n')));
    }

    // The sounds of effects survive the window's save and open: one part for the same file used twice, one relationship, the effect still editable with its sound, a
    // second save the same; an .odp keeps them in its package and reads them back. Fails when off: yes (with the sounds not kept in the file, the opened effect has none).
    void windowSoundSurvivesSaveAndOpen()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray wav = soundWav();
        for (const char *ext : {"pptx", "odp"}) {
            DeckWindow w;
            w.resize(1200, 800);
            w.show();
            Editor *ed = w.editor();
            triggerSlide(ed, animTiming(animSteps({animFadeIn(10, 500), animFadeIn(11, 500), animFadeIn(12, 500)})));
            Page &page = *ed->doc()->pages[0];
            const QString id = ed->doc()->addMedia(wav, QStringLiteral("audio/wav"), QStringLiteral("wav"));
            deck::AnimSequence seq = deck::readAnimations(page, ed->doc());
            QCOMPARE(int(seq.effects.size()), 3);
            for (int i : {0, 1}) {
                seq.effects[i].sound = deck::SoundKind::File;
                seq.effects[i].soundMedia = id;
                seq.effects[i].soundName = QStringLiteral("tone.wav");
            }
            seq.effects[2].sound = deck::SoundKind::StopPrevious;
            deck::setAnimations(*ed->doc(), page, seq);
            w.setNotifier([](const QString &, const QString &) {});
            const QString path = dir.filePath(QStringLiteral("sound.") + QLatin1String(ext));
            QVERIFY2(w.saveTo(path), ext);
            if (QLatin1String(ext) == QLatin1String("odp")) {
                QString exportError;
                QStringList told;
                const QByteArray bytes = deck::exportOdp(*ed->doc(), false, &exportError, &told);
                QVERIFY(!bytes.isEmpty());
                QVERIFY2(told.isEmpty(), qPrintable(told.join(QLatin1Char('|'))));
                // The sound is one part of the package, named by both effects, and the third effect stops it.
                QMap<QString, QByteArray> pack;
                QString err;
                QVERIFY2(readZip(bytes, pack, &err), qPrintable(err));
                int parts = 0;
                for (auto it = pack.cbegin(); it != pack.cend(); ++it) parts += it.value() == wav;
                QCOMPARE(parts, 1);
                const QString content = QString::fromUtf8(pack.value(QStringLiteral("content.xml")));
                QCOMPARE(int(content.count(QStringLiteral("<anim:audio "))), 2);
                QCOMPARE(int(content.count(QStringLiteral("anim:command=\"stop-audio\""))), 1);
                DeckWindow again;
                QVERIFY2(again.openFile(path), ext);
                const deck::AnimSequence back = deck::readAnimations(*again.editor()->doc()->pages[0], again.editor()->doc());
                QCOMPARE(int(back.effects.size()), 3);
                for (const deck::Anim &a : back.effects) QVERIFY(!a.custom());
                QCOMPARE(back.effects[0].sound, deck::SoundKind::File);
                QCOMPARE(back.effects[0].soundName, QStringLiteral("tone.wav"));
                QCOMPARE(again.editor()->doc()->media.value(back.effects[0].soundMedia).bytes, wav);
                QCOMPARE(back.effects[1].soundMedia, back.effects[0].soundMedia);
                QCOMPARE(back.effects[2].sound, deck::SoundKind::StopPrevious);
                continue;
            }
            QFile file(path);
            QVERIFY(file.open(QIODevice::ReadOnly));
            QMap<QString, QByteArray> zip;
            QString err;
            QVERIFY2(readZip(file.readAll(), zip, &err), qPrintable(err));
            // One part holds the sound, one relationship names it, and the timing names that relationship twice.
            QStringList soundParts;
            for (auto it = zip.cbegin(); it != zip.cend(); ++it)
                if (it.value() == wav) soundParts << it.key();
            QCOMPARE(soundParts.size(), 1);
            const QString rels = QString::fromUtf8(zip.value(QStringLiteral("ppt/slides/_rels/slide1.xml.rels")));
            QCOMPARE(rels.count(QStringLiteral("relationships/audio\"")), 1);
            const QString slideXml = QString::fromUtf8(zip.value(QStringLiteral("ppt/slides/slide1.xml")));
            QVERIFY(!slideXml.contains(QStringLiteral("media:")));
            static const QRegularExpression embeds(QStringLiteral("<p:sndTgt r:embed=\"(rId\\d+)\" name=\"tone.wav\"/>"));
            QStringList used;
            for (auto it = embeds.globalMatch(slideXml); it.hasNext();) used << it.next().captured(1);
            QCOMPARE(used.size(), 2);
            QCOMPARE(used[0], used[1]);
            QVERIFY(rels.contains(QStringLiteral("Id=\"") + used[0] + QStringLiteral("\"")));
            QVERIFY(QString::fromUtf8(zip.value(QStringLiteral("[Content_Types].xml"))).contains(QStringLiteral("wav")));
            // Opened again, the effects are the same and editable, with the sound's own bytes.
            DeckWindow second;
            QVERIFY2(second.openFile(path), ext);
            Document *opened = second.editor()->doc();
            const deck::AnimSequence back = deck::readAnimations(*opened->pages[0], opened);
            QCOMPARE(int(back.effects.size()), 3);
            for (const deck::Anim &a : back.effects) QVERIFY(!a.custom());
            QCOMPARE(back.effects[0].sound, deck::SoundKind::File);
            QCOMPARE(back.effects[0].soundName, QStringLiteral("tone.wav"));
            QCOMPARE(opened->media.value(back.effects[0].soundMedia).bytes, wav);
            QCOMPARE(back.effects[1].soundMedia, back.effects[0].soundMedia);
            QCOMPARE(back.effects[2].sound, deck::SoundKind::StopPrevious);
            // Saved again, the same timing.
            second.setNotifier([](const QString &, const QString &) {});
            const QString again = dir.filePath(QStringLiteral("again.pptx"));
            QVERIFY(second.saveTo(again));
            QFile file2(again);
            QVERIFY(file2.open(QIODevice::ReadOnly));
            QMap<QString, QByteArray> zip2;
            QVERIFY(readZip(file2.readAll(), zip2, &err));
            auto timingOf = [](const QMap<QString, QByteArray> &z) {
                const QString x = QString::fromUtf8(z.value(QStringLiteral("ppt/slides/slide1.xml")));
                return x.mid(x.indexOf(QStringLiteral("<p:timing")));
            };
            QVERIFY(timingOf(zip2).contains(QStringLiteral("name=\"tone.wav\"")));
            QCOMPARE(timingOf(zip2).count(QStringLiteral("<p:sndTgt ")), 2);
            DeckWindow third;
            QVERIFY(third.openFile(again));
            third.setNotifier([](const QString &, const QString &) {});
            const QString last = dir.filePath(QStringLiteral("last.pptx"));
            QVERIFY(third.saveTo(last));
            QFile file3(last);
            QVERIFY(file3.open(QIODevice::ReadOnly));
            QMap<QString, QByteArray> zip3;
            QVERIFY(readZip(file3.readAll(), zip3, &err));
            QCOMPARE(timingOf(zip3), timingOf(zip2));
        }
    }

    // A file whose effect sound is larger than the most (32 MB) is read without that sound, and the person is told; the part is not read at all (counted:
    // nothing of it is kept among the media). Fails when off: yes (with the limit off, the large sound is kept).
    void importLeavesOutASoundOverTheLimit()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QString path;
        {
            DeckWindow w;
            w.resize(1200, 800);
            w.show();
            Editor *ed = w.editor();
            triggerSlide(ed, animTiming(animSteps({animFadeIn(10, 500)})));
            Page &page = *ed->doc()->pages[0];
            const QString id = ed->doc()->addMedia(soundWav(), QStringLiteral("audio/wav"), QStringLiteral("wav"));
            deck::AnimSequence seq = deck::readAnimations(page, ed->doc());
            seq.effects[0].sound = deck::SoundKind::File;
            seq.effects[0].soundMedia = id;
            seq.effects[0].soundName = QStringLiteral("tone.wav");
            deck::setAnimations(*ed->doc(), page, seq);
            w.setNotifier([](const QString &, const QString &) {});
            path = dir.filePath(QStringLiteral("small.pptx"));
            QVERIFY(w.saveTo(path));
        }
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QMap<QString, QByteArray> zip;
        QString err;
        QVERIFY2(readZip(file.readAll(), zip, &err), qPrintable(err));
        file.close();
        ZipWriter out;
        for (auto it = zip.cbegin(); it != zip.cend(); ++it) {
            if (it.value() == soundWav()) out.add(it.key(), QByteArray(int(deck::kMaxEffectSoundBytes) + 1, '\0'), true);
            else out.add(it.key(), it.value(), true);
        }
        const QString big = dir.filePath(QStringLiteral("big.pptx"));
        QFile bigFile(big);
        QVERIFY(bigFile.open(QIODevice::WriteOnly));
        bigFile.write(out.finish());
        bigFile.close();
        QStringList told;
        DeckWindow opened;
        opened.setNotifier([&told](const QString &, const QString &text) { told << text; });
        QVERIFY(opened.openFile(big));
        Document *doc = opened.editor()->doc();
        QVERIFY(doc->media.isEmpty());
        const deck::AnimSequence seq = deck::readAnimations(*doc->pages[0], doc);
        QCOMPARE(int(seq.effects.size()), 1);
        QCOMPARE(seq.effects[0].sound, deck::SoundKind::None);
    }

    // ---- the sound a click on a shape plays (Dec 27 2026) ----

    static const Item *itemNamed(const Document &d, const QString &name)
    {
        for (const auto &it : d.pages[0]->items)
            if (it->name == name) return it.get();
        return nullptr;
    }
    // Three boxes with a click action: 1 jumps and plays the sound, 2 only plays it, 3 opens an address and plays the same sound. Saved to `path`.
    static bool writeClickSoundFile(const QString &path, const QByteArray &wav)
    {
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        Editor *ed = w.editor();
        triggerSlide(ed, QString());
        const QString id = ed->doc()->addMedia(wav, QStringLiteral("audio/wav"), QStringLiteral("wav"));
        const QStringList links = {QStringLiteral("#next"), QString(), QStringLiteral("https://example.test/page")};
        for (int i = 0; i < 3; ++i) {
            Item *box = ed->doc()->pages[0]->items[ed->doc()->pages[0]->items.size() - 3 + i].get();
            box->hyperlink = links[i];
            box->clickSoundMedia = id;
            box->clickSoundName = QStringLiteral("tone.wav");
        }
        w.setNotifier([](const QString &, const QString &) {});
        return w.saveTo(path);
    }
    static bool rewriteZipSounds(const QString &from, const QString &to, const QByteArray &wav, const QByteArray &instead, bool remove)
    {
        QFile in(from);
        if (!in.open(QIODevice::ReadOnly)) return false;
        QMap<QString, QByteArray> zip;
        QString err;
        if (!readZip(in.readAll(), zip, &err)) return false;
        ZipWriter out;
        for (auto it = zip.cbegin(); it != zip.cend(); ++it) {
            if (it.value() == wav && remove) continue;
            out.add(it.key(), it.value() == wav ? instead : it.value(), true);
        }
        QFile f(to);
        if (!f.open(QIODevice::WriteOnly)) return false;
        f.write(out.finish());
        return true;
    }

    // A click sound is read from a presentation file and saved back, in both formats: one part for the file used three times, the action kept beside it, a second
    // save the same. Fails when off: yes (with the sound not read or not written, the opened shapes have none).
    void clickSoundSurvivesSaveAndOpen()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray wav = soundWav();
        for (const char *ext : {"pptx", "odp"}) {
            const QString path = dir.filePath(QStringLiteral("click.") + QLatin1String(ext));
            QVERIFY2(writeClickSoundFile(path, wav), ext);
            QFile file(path);
            QVERIFY(file.open(QIODevice::ReadOnly));
            QMap<QString, QByteArray> zip;
            QString err;
            QVERIFY2(readZip(file.readAll(), zip, &err), qPrintable(err));
            int parts = 0;
            for (auto it = zip.cbegin(); it != zip.cend(); ++it) parts += it.value() == wav;
            QCOMPARE(parts, 1);
            if (QLatin1String(ext) == QLatin1String("pptx")) {
                const QString slideXml = QString::fromUtf8(zip.value(QStringLiteral("ppt/slides/slide1.xml")));
                QCOMPARE(int(slideXml.count(QStringLiteral("<a:snd r:embed=\"rId"))), 3);
                QVERIFY(!slideXml.contains(QStringLiteral("media:")));
            } else {
                QCOMPARE(int(QString::fromUtf8(zip.value(QStringLiteral("content.xml"))).count(QStringLiteral("presentation:action=\"sound\""))), 3);
            }
            DeckWindow again;
            QVERIFY2(again.openFile(path), ext);
            Document *d = again.editor()->doc();
            const QStringList links = {QStringLiteral("#next"), QString(), QStringLiteral("https://example.test/page")};
            QCOMPARE(int(d->media.size()), 1);
            for (int i = 0; i < 3; ++i) {
                const Item *box = itemNamed(*d, QStringLiteral("Box %1").arg(i + 1));
                QVERIFY2(box, ext);
                QCOMPARE(d->media.value(box->clickSoundMedia).bytes, wav);
                QCOMPARE(box->clickSoundName, QStringLiteral("tone.wav"));
                QCOMPARE(box->hyperlink, links[i]);
            }
            // Saved again, still one part and three sounds.
            again.setNotifier([](const QString &, const QString &) {});
            const QString second = dir.filePath(QStringLiteral("second.") + QLatin1String(ext));
            QVERIFY(again.saveTo(second));
            DeckWindow third;
            QVERIFY2(third.openFile(second), ext);
            QCOMPARE(int(third.editor()->doc()->media.size()), 1);
            QCOMPARE(third.editor()->doc()->media.value(itemNamed(*third.editor()->doc(), QStringLiteral("Box 2"))->clickSoundMedia).bytes, wav);
        }
    }

    // ---- choosing the click sound in the link box (Dec 28 2026) ----

    static void setUpSoundBox(SoundBox &b, const QString &file)
    {
        b.w.resize(1200, 800);
        b.w.show();
        b.w.setNotifier([](const QString &, const QString &) {});
        auto shape = std::make_shared<ShapeItem>();
        shape->rect = QRectF(40, 40, 200, 100);
        shape->fill = Fill::solid(ColorRef::rgb(QColor(200, 60, 40)));
        b.ed()->doc()->pages[0]->items.push_back(shape);
        b.id = shape->id;
        b.ed()->select(b.id);
        b.file = file;
        b.w.setSoundFilePicker([&b] { return b.file; });
        b.ed()->undoStack()->clear();
    }
    static QString writeSoundFile(const QTemporaryDir &dir, const QString &name, const QByteArray &bytes)
    {
        QFile f(dir.filePath(name));
        if (!f.open(QIODevice::WriteOnly)) return QString();
        f.write(bytes);
        return f.fileName();
    }
    // Opens the link box on the selected shape, runs `fill`, and presses OK.
    static void linkBox(SoundBox &b, const std::function<void(QDialog *)> &fill)
    {
        withDialog([&] { b.w.act(QStringLiteral("insert.link"))->trigger(); }, QStringLiteral("linkDialog"), fill);
    }
    static QCheckBox *playBox(QDialog *dlg) { return dlg->findChild<QCheckBox *>(QStringLiteral("linkPlaySound")); }
    static QComboBox *soundList(QDialog *dlg) { return dlg->findChild<QComboBox *>(QStringLiteral("linkSound")); }
    static int clicksPlayed(Document *doc, const Item *shape)
    {
        LayoutCache cache;
        SlideShow show(doc, &cache, 0);
        show.resize(doc->pageSize().toSize());
        int plays = 0;
        show.effectSounds()->setOutput([&plays](const EffectSounds::Request &r) { plays += r.kind == EffectSounds::Request::Kind::Play ? 1 : 0; });
        QTest::mouseClick(&show, Qt::LeftButton, Qt::NoModifier, shape->bounds().center().toPoint());
        return plays;
    }

    // The sound picked in the link box is kept on the shape as a sound read from a file is (the same bytes, named by its file, kept once), the shape has no action, and
    // the show plays it on a click. Fails when off: yes (with the choice not stored, the shape has no sound).
    void linkBoxChoosesAClickSoundWithNoAction()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        SoundBox b;
        setUpSoundBox(b, writeSoundFile(dir, QStringLiteral("tone.wav"), soundWav()));
        const qsizetype before = b.ed()->doc()->media.size();
        linkBox(b, [&](QDialog *dlg) {
            QVERIFY(playBox(dlg)->isVisible());
            QVERIFY(!playBox(dlg)->isChecked());
            QVERIFY(!soundList(dlg)->isEnabled());
            playBox(dlg)->click();
            QVERIFY(playBox(dlg)->isChecked());
            QVERIFY(soundList(dlg)->isEnabled());
            QCOMPARE(soundList(dlg)->currentText(), QStringLiteral("tone.wav"));
        });
        const Item *shape = b.shape();
        QCOMPARE(b.ed()->doc()->media.value(shape->clickSoundMedia).bytes, soundWav());
        QCOMPARE(shape->clickSoundName, QStringLiteral("tone.wav"));
        QVERIFY(shape->hyperlink.isEmpty());
        QCOMPARE(b.ed()->doc()->media.size(), before + 1);
        QCOMPARE(clicksPlayed(b.ed()->doc(), shape), 1);
    }

    // The sound and an action chosen in the same box are one step of Undo (and of Redo). Fails when off: yes (with the sound set outside the step, one Undo leaves it).
    void linkBoxSoundAndActionAreOneUndoStep()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        SoundBox b;
        setUpSoundBox(b, writeSoundFile(dir, QStringLiteral("tone.wav"), soundWav()));
        linkBox(b, [&](QDialog *dlg) {
            dlg->findChild<QLineEdit *>(QStringLiteral("linkAddress"))->setText(QStringLiteral("https://example.test/page"));
            playBox(dlg)->click();
        });
        QCOMPARE(b.shape()->hyperlink, QStringLiteral("https://example.test/page"));
        QVERIFY(!b.shape()->clickSoundMedia.isEmpty());
        QCOMPARE(b.ed()->undoStack()->count(), 1);
        b.ed()->undoStack()->undo();
        QVERIFY(b.shape()->hyperlink.isEmpty());
        QVERIFY(b.shape()->clickSoundMedia.isEmpty());
        b.ed()->undoStack()->redo();
        QCOMPARE(b.shape()->hyperlink, QStringLiteral("https://example.test/page"));
        QVERIFY(!b.shape()->clickSoundMedia.isEmpty());
    }

    // Clearing the check box takes the sound away (as one step), and the action stays. Fails when off: yes (with the box ignored, the sound stays).
    void linkBoxClearingTheBoxRemovesTheClickSound()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        SoundBox b;
        setUpSoundBox(b, writeSoundFile(dir, QStringLiteral("tone.wav"), soundWav()));
        b.shape()->hyperlink = QStringLiteral("https://example.test/page");
        linkBox(b, [&](QDialog *dlg) { playBox(dlg)->click(); });
        QVERIFY(!b.shape()->clickSoundMedia.isEmpty());
        b.ed()->undoStack()->clear();
        linkBox(b, [&](QDialog *dlg) {
            QVERIFY(playBox(dlg)->isChecked());
            playBox(dlg)->click();
            QVERIFY(!playBox(dlg)->isChecked());
            QVERIFY(!soundList(dlg)->isEnabled());
        });
        QVERIFY(b.shape()->clickSoundMedia.isEmpty());
        QVERIFY(b.shape()->clickSoundName.isEmpty());
        QCOMPARE(b.shape()->hyperlink, QStringLiteral("https://example.test/page"));
        QCOMPARE(b.ed()->undoStack()->count(), 1);
        b.ed()->undoStack()->undo();
        QVERIFY(!b.shape()->clickSoundMedia.isEmpty());
    }

    // A sound chosen in the box is saved and read back in both formats, with its action, and plays in the show opened from the file. Fails when off: yes (with the
    // choice not stored, nothing is saved).
    void linkBoxClickSoundSurvivesSaveAndOpen()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        for (const char *ext : {"pptx", "odp"}) {
            SoundBox b;
            setUpSoundBox(b, writeSoundFile(dir, QStringLiteral("tone.wav"), soundWav()));
            linkBox(b, [&](QDialog *dlg) {
                dlg->findChild<QLineEdit *>(QStringLiteral("linkAddress"))->setText(QStringLiteral("https://example.test/page"));
                playBox(dlg)->click();
            });
            const QString path = dir.filePath(QStringLiteral("chosen.") + QLatin1String(ext));
            QVERIFY2(b.w.saveTo(path), ext);
            DeckWindow again;
            QVERIFY2(again.openFile(path), ext);
            const Item *shape = nullptr;
            for (const auto &it : again.editor()->doc()->pages[0]->items)
                if (!it->clickSoundMedia.isEmpty()) shape = it.get();
            QVERIFY2(shape, ext);
            QCOMPARE(again.editor()->doc()->media.value(shape->clickSoundMedia).bytes, soundWav());
            QCOMPARE(shape->clickSoundName, QStringLiteral("tone.wav"));
            QCOMPARE(shape->hyperlink, QStringLiteral("https://example.test/page"));
            // Opened again and saved with no action: the sound alone is kept too.
            b.shape()->hyperlink.clear();
            const QString alone = dir.filePath(QStringLiteral("alone.") + QLatin1String(ext));
            QVERIFY2(b.w.saveTo(alone), ext);
            DeckWindow third;
            QVERIFY2(third.openFile(alone), ext);
            shape = nullptr;
            for (const auto &it : third.editor()->doc()->pages[0]->items)
                if (!it->clickSoundMedia.isEmpty()) shape = it.get();
            QVERIFY2(shape, ext);
            QVERIFY2(shape->hyperlink.isEmpty(), ext);
            QCOMPARE(clicksPlayed(third.editor()->doc(), shape), 1);
        }
    }

    // A file over the most (32 MB) is refused in the box with the message the effects give: the box is left unchecked and nothing is kept. Fails when off: yes (with the
    // limit off, the file is kept and the box checked).
    void linkBoxRefusesAClickSoundOverTheLimit()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QByteArray big = soundWav();
        big.resize(int(deck::kMaxEffectSoundBytes) + 1);
        SoundBox b;
        setUpSoundBox(b, writeSoundFile(dir, QStringLiteral("big.wav"), big));
        const qsizetype before = b.ed()->doc()->media.size();
        QStringList told;
        QTimer closer;   // the message boxes, closed as they come
        closer.setInterval(10);
        QObject::connect(&closer, &QTimer::timeout, &closer, [&told] {
            if (auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
                told << box->text();
                box->close();
            }
        });
        closer.start();
        linkBox(b, [&](QDialog *dlg) {
            playBox(dlg)->click();
            QVERIFY(!playBox(dlg)->isChecked());
            QVERIFY(!soundList(dlg)->isEnabled());
        });
        QCOMPARE(told.size(), 1);
        QVERIFY2(told.first().contains(QStringLiteral("too large for the sound of an effect")), qPrintable(told.first()));
        QVERIFY(b.shape()->clickSoundMedia.isEmpty());
        QCOMPARE(b.ed()->doc()->media.size(), before);
        QCOMPARE(b.ed()->undoStack()->count(), 0);
    }

    // The box opened on a shape that has a click sound shows it chosen, and pressing OK with it unchanged changes nothing (no step of Undo). Fails when off: yes (with
    // the sound not shown, the box is unchecked).
    void linkBoxShowsTheClickSoundTheShapeHas()
    {
        SoundBox b;
        setUpSoundBox(b, QString());
        const QString media = b.ed()->doc()->addMedia(soundWav(), QStringLiteral("audio/wav"), QStringLiteral("wav"));
        b.shape()->clickSoundMedia = media;
        b.shape()->clickSoundName = QStringLiteral("chime.wav");
        b.ed()->undoStack()->clear();
        linkBox(b, [&](QDialog *dlg) {
            QVERIFY(playBox(dlg)->isChecked());
            QVERIFY(soundList(dlg)->isEnabled());
            QCOMPARE(soundList(dlg)->currentText(), QStringLiteral("chime.wav"));
        });
        QCOMPARE(b.shape()->clickSoundMedia, media);
        QCOMPARE(b.shape()->clickSoundName, QStringLiteral("chime.wav"));
        QCOMPARE(b.ed()->undoStack()->count(), 0);
    }

    // ---- finishing the click sound (Dec 28 2026): stopping the sounds, the box's rough edges, and no sounds piled up ----

    static QStringList requestsOf(Document *doc, const QPoint &at)
    {
        LayoutCache cache;
        SlideShow show(doc, &cache, 0);
        show.resize(doc->pageSize().toSize());
        QStringList events;
        show.effectSounds()->setOutput([&events](const EffectSounds::Request &r) { events << (r.kind == EffectSounds::Request::Kind::Play ? QStringLiteral("play") : QStringLiteral("stop")); });
        QTest::mouseClick(&show, Qt::LeftButton, Qt::NoModifier, at);
        return events;
    }

    // A click that stops the sounds is written as the click's endSnd and read back, alone, with a link, and with a program action the file keeps; it is not written for
    // a shape that does not stop them. Fails when off: yes (with the flag not written, the file has no endSnd).
    void clickThatStopsSoundsSurvivesSaveAndOpenInPptx()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        for (int variant = 0; variant < 4; ++variant) {
            SoundBox b;
            setUpSoundBox(b, QString());
            b.shape()->clickStopsSound = variant != 3;
            if (variant == 1) b.shape()->hyperlink = QStringLiteral("https://example.test/page");
            if (variant == 2) b.shape()->keptClick = QString(QChar(0x1F)) + QStringLiteral("<a:hlinkClick action=\"ppaction://program\"/>");
            const QString path = dir.filePath(QStringLiteral("stops%1.pptx").arg(variant));
            QVERIFY(b.w.saveTo(path));
            QFile file(path);
            QVERIFY(file.open(QIODevice::ReadOnly));
            QMap<QString, QByteArray> zip;
            QString err;
            QVERIFY2(readZip(file.readAll(), zip, &err), qPrintable(err));
            QCOMPARE(int(QString::fromUtf8(zip.value(QStringLiteral("ppt/slides/slide1.xml"))).count(QStringLiteral("endSnd=\"1\""))), variant == 3 ? 0 : 1);
            DeckWindow again;
            QVERIFY(again.openFile(path));
            const Item *shape = nullptr;
            for (const auto &it : again.editor()->doc()->pages[0]->items)
                if (it->type() == ItemType::Shape) shape = it.get();
            QVERIFY(shape);
            QCOMPARE(shape->clickStopsSound, variant != 3);
            QVERIFY(shape->clickSoundMedia.isEmpty());
            if (variant == 1) QCOMPARE(shape->hyperlink, QStringLiteral("https://example.test/page"));
            if (variant == 2) {
                QVERIFY(shape->keptClick.contains(QStringLiteral("ppaction://program")));
                QVERIFY(!shape->keptClick.contains(QStringLiteral("endSnd")));
            }
        }
    }

    // In the show, a click on a shape that stops the sounds stops them, plays none, and stays on the slide (as a click on a shape with a sound alone does); a click on one
    // that does not stop them goes on to the next slide. Fails when off: yes (with the click's area not made for it, the click goes on to the next slide).
    void clickThatStopsSoundsStopsInTheShow()
    {
        auto d = showDeck(2);
        Page &slide = *d->pages[0];
        slide.items.clear();
        auto box = std::make_shared<ShapeItem>();
        box->rect = QRectF(40, 40, 200, 100);
        box->fill = Fill::solid(ColorRef::rgb(QColor(200, 60, 40)));
        box->clickStopsSound = true;
        slide.items.push_back(box);
        LayoutCache cache;
        SlideShow show(d.get(), &cache, 0);
        show.resize(d->pageSize().toSize());
        QStringList events;
        show.effectSounds()->setOutput([&events](const EffectSounds::Request &r) { events << (r.kind == EffectSounds::Request::Kind::Play ? QStringLiteral("play") : QStringLiteral("stop")); });
        QTest::mouseClick(&show, Qt::LeftButton, Qt::NoModifier, box->bounds().center().toPoint());
        QCOMPARE(events, QStringList{QStringLiteral("stop")});
        QCOMPARE(show.currentSlide(), 0);
        box->clickStopsSound = false;
        SlideShow other(d.get(), &cache, 0);
        other.resize(d->pageSize().toSize());
        QTest::mouseClick(&other, Qt::LeftButton, Qt::NoModifier, box->bounds().center().toPoint());
        QTRY_COMPARE(other.currentSlide(), 1);
    }

    // Saved as a presentation of the other format, a click that stops the sounds is left off (that format has no way to say it) and the file still opens. Fails when off: no.
    void clickThatStopsSoundsInOdpIsLeftOffAndFileOpens()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        SoundBox b;
        setUpSoundBox(b, QString());
        b.shape()->clickStopsSound = true;
        const QString path = dir.filePath(QStringLiteral("stops.odp"));
        QVERIFY(b.w.saveTo(path));
        DeckWindow again;
        QVERIFY(again.openFile(path));
        for (const auto &it : again.editor()->doc()->pages[0]->items) QVERIFY(!it->clickStopsSound);
    }

    // The list in the link box offers Stop Previous Sound for a click: choosing it stores the stopping with no sound (one step of Undo), the box shows it when opened again, and
    // choosing No Sound there takes it away. Fails when off: yes (with the choice not stored, the shape stops nothing).
    void linkBoxChoosesStopPreviousSound()
    {
        SoundBox b;
        setUpSoundBox(b, QString());
        linkBox(b, [&](QDialog *dlg) {
            playBox(dlg)->setChecked(true);
            soundList(dlg)->setEnabled(true);
            const int stop = soundList(dlg)->findText(QStringLiteral("Stop Previous Sound"));
            QVERIFY(stop >= 0);
            soundList(dlg)->setCurrentIndex(stop);
        });
        QVERIFY(b.shape()->clickStopsSound);
        QVERIFY(b.shape()->clickSoundMedia.isEmpty());
        QCOMPARE(b.ed()->undoStack()->count(), 1);
        QCOMPARE(requestsOf(b.ed()->doc(), b.shape()->bounds().center().toPoint()), QStringList{QStringLiteral("stop")});
        linkBox(b, [&](QDialog *dlg) {
            QVERIFY(playBox(dlg)->isChecked());
            QCOMPARE(soundList(dlg)->currentText(), QStringLiteral("Stop Previous Sound"));
            soundList(dlg)->setCurrentIndex(soundList(dlg)->findText(QStringLiteral("No Sound")));
        });
        QVERIFY(!b.shape()->clickStopsSound);
        b.ed()->undoStack()->undo();
        QVERIFY(b.shape()->clickStopsSound);
        b.ed()->undoStack()->undo();
        QVERIFY(!b.shape()->clickStopsSound);
    }

    // Play sound checked with No Sound chosen is the same as the box unchecked: nothing is stored (no step of Undo), and the box opens unchecked after. With a sound
    // already on the shape it takes the sound away, as the unchecked box does. Fails when off: yes (with No Sound counted as the file, the sound is kept).
    void linkBoxCheckedWithNoSoundIsUnchecked()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        SoundBox b;
        setUpSoundBox(b, writeSoundFile(dir, QStringLiteral("tone.wav"), soundWav()));
        linkBox(b, [&](QDialog *dlg) {
            playBox(dlg)->click();
            QVERIFY(playBox(dlg)->isChecked());
            soundList(dlg)->setCurrentIndex(soundList(dlg)->findText(QStringLiteral("No Sound")));
        });
        QVERIFY(b.shape()->clickSoundMedia.isEmpty());
        QVERIFY(b.shape()->clickSoundName.isEmpty());
        QVERIFY(!b.shape()->clickStopsSound);
        QCOMPARE(b.ed()->undoStack()->count(), 0);
        linkBox(b, [&](QDialog *dlg) { QVERIFY(!playBox(dlg)->isChecked()); });
        // A shape that has a sound: checked with No Sound takes it away.
        const QString media = b.ed()->doc()->addMedia(soundWav(), QStringLiteral("audio/wav"), QStringLiteral("wav"));
        b.shape()->clickSoundMedia = media;
        b.shape()->clickSoundName = QStringLiteral("chime.wav");
        linkBox(b, [&](QDialog *dlg) {
            QVERIFY(playBox(dlg)->isChecked());
            soundList(dlg)->setCurrentIndex(soundList(dlg)->findText(QStringLiteral("No Sound")));
        });
        QVERIFY(b.shape()->clickSoundMedia.isEmpty());
        QCOMPARE(b.ed()->undoStack()->count(), 1);
        linkBox(b, [&](QDialog *dlg) { QVERIFY(!playBox(dlg)->isChecked()); });
    }

    // Remove Link on a shape with a link and a click sound removes the link and keeps the sound (the box says so: Play sound stays checked), in one step of Undo that brings
    // the link back. Fails when off: yes (with the sound cleared by Remove Link, the sound is gone).
    void linkBoxRemoveLinkKeepsTheClickSound()
    {
        SoundBox b;
        setUpSoundBox(b, QString());
        const QString media = b.ed()->doc()->addMedia(soundWav(), QStringLiteral("audio/wav"), QStringLiteral("wav"));
        b.shape()->clickSoundMedia = media;
        b.shape()->clickSoundName = QStringLiteral("chime.wav");
        b.shape()->hyperlink = QStringLiteral("https://example.test/page");
        b.ed()->undoStack()->clear();
        linkBox(b, [&](QDialog *dlg) {
            QVERIFY(playBox(dlg)->isChecked());
            QPushButton *remove = nullptr;
            for (auto *button : dlg->findChildren<QPushButton *>())
                if (button->text() == QStringLiteral("Remove Link")) remove = button;
            QVERIFY(remove);
            remove->click();
        });
        QVERIFY(b.shape()->hyperlink.isEmpty());
        QCOMPARE(b.shape()->clickSoundMedia, media);
        QCOMPARE(b.shape()->clickSoundName, QStringLiteral("chime.wav"));
        QCOMPARE(b.ed()->undoStack()->count(), 1);
        b.ed()->undoStack()->undo();
        QCOMPARE(b.shape()->hyperlink, QStringLiteral("https://example.test/page"));
        QCOMPARE(b.shape()->clickSoundMedia, media);
        // And on a shape with the stopping and a link: the link goes, the stopping stays.
        b.ed()->undoStack()->clear();
        b.shape()->clickSoundMedia.clear();
        b.shape()->clickSoundName.clear();
        b.shape()->clickStopsSound = true;
        linkBox(b, [&](QDialog *dlg) {
            QVERIFY(playBox(dlg)->isChecked());
            for (auto *button : dlg->findChildren<QPushButton *>())
                if (button->text() == QStringLiteral("Remove Link")) button->click();
        });
        QVERIFY(b.shape()->hyperlink.isEmpty());
        QVERIFY(b.shape()->clickStopsSound);
        QCOMPARE(b.ed()->undoStack()->count(), 1);
    }

    // A click that plays a sound while one is playing stops the first and then plays the new one (never two at once), and leaving the slide or ending the show stops what plays.
    // Fails when off: yes (without the stop before it, two plays follow each other).
    void clickSoundStopsTheOneThatPlays()
    {
        auto d = showDeck(2);
        Page &slide = *d->pages[0];
        slide.items.clear();
        const QString id = d->addMedia(soundWav(), QStringLiteral("audio/wav"), QStringLiteral("wav"));
        std::shared_ptr<ShapeItem> boxes[2];
        for (int i = 0; i < 2; ++i) {
            boxes[i] = std::make_shared<ShapeItem>();
            boxes[i]->rect = QRectF(40, 20 + 150 * i, 200, 100);
            boxes[i]->fill = Fill::solid(ColorRef::rgb(QColor(200, 60, 40)));
            boxes[i]->clickSoundMedia = id;
            slide.items.push_back(boxes[i]);
        }
        LayoutCache cache;
        SlideShow show(d.get(), &cache, 0);
        show.resize(d->pageSize().toSize());
        QStringList events;
        show.effectSounds()->setOutput([&events](const EffectSounds::Request &r) { events << (r.kind == EffectSounds::Request::Kind::Play ? QStringLiteral("play") : QStringLiteral("stop")); });
        QTest::mouseClick(&show, Qt::LeftButton, Qt::NoModifier, boxes[0]->bounds().center().toPoint());
        QTest::mouseClick(&show, Qt::LeftButton, Qt::NoModifier, boxes[1]->bounds().center().toPoint());
        QCOMPARE(events.count(QStringLiteral("play")), 2);
        const qsizetype second = events.lastIndexOf(QStringLiteral("play"));
        QVERIFY2(second > 0 && events[second - 1] == QLatin1String("stop"), qPrintable(events.join(QLatin1Char(' '))));
        QCOMPARE(events.last(), QStringLiteral("play"));
        // The show ends: what plays is stopped.
        show.close();
        QCOMPARE(events.last(), QStringLiteral("stop"));
    }

    // Leaving the slide stops the sound a click started. Fails when off: yes (with nothing stopped at the slide change, the last request is the play).
    void clickSoundStopsWhenTheSlideIsLeft()
    {
        auto d = showDeck(2);
        Page &slide = *d->pages[0];
        slide.items.clear();
        const QString id = d->addMedia(soundWav(), QStringLiteral("audio/wav"), QStringLiteral("wav"));
        auto box = std::make_shared<ShapeItem>();
        box->rect = QRectF(40, 40, 200, 100);
        box->fill = Fill::solid(ColorRef::rgb(QColor(200, 60, 40)));
        box->clickSoundMedia = id;
        slide.items.push_back(box);
        LayoutCache cache;
        SlideShow show(d.get(), &cache, 0);
        show.resize(d->pageSize().toSize());
        QStringList events;
        show.effectSounds()->setOutput([&events](const EffectSounds::Request &r) { events << (r.kind == EffectSounds::Request::Kind::Play ? QStringLiteral("play") : QStringLiteral("stop")); });
        QTest::mouseClick(&show, Qt::LeftButton, Qt::NoModifier, box->bounds().center().toPoint());
        QCOMPARE(events.last(), QStringLiteral("play"));
        QTest::keyClick(&show, Qt::Key_Right);
        QTRY_COMPARE(show.currentSlide(), 1);
        QCOMPARE(events.last(), QStringLiteral("stop"));
    }

    // A click sound whose part is missing or larger than the most (32 MB) is read without the sound, the shape and its action kept, and the person told; the large part
    // is not kept among the media. Fails when off: yes (with the limit off, the large sound is kept).
    void clickSoundMissingOrTooLargeIsLeftOut()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray wav = soundWav();
        for (const char *ext : {"pptx", "odp"})
            for (bool missing : {true, false}) {
                const QString good = dir.filePath(QStringLiteral("good.") + QLatin1String(ext));
                const QString bad = dir.filePath(QStringLiteral("bad.") + QLatin1String(ext));
                QVERIFY2(writeClickSoundFile(good, wav), ext);
                QVERIFY2(rewriteZipSounds(good, bad, wav, QByteArray(int(deck::kMaxEffectSoundBytes) + 1, '\0'), missing), ext);
                QStringList told;
                DeckWindow opened;
                opened.setNotifier([&told](const QString &, const QString &text) { told << text; });
                QVERIFY2(opened.openFile(bad), ext);
                Document *d = opened.editor()->doc();
                QVERIFY2(d->media.isEmpty(), ext);
                for (int i = 1; i <= 3; ++i) {
                    const Item *box = itemNamed(*d, QStringLiteral("Box %1").arg(i));
                    QVERIFY2(box, ext);
                    QVERIFY2(box->clickSoundMedia.isEmpty(), ext);
                }
                QCOMPARE(itemNamed(*d, QStringLiteral("Box 1"))->hyperlink, QStringLiteral("#next"));
                if (!missing) QVERIFY2(told.join(QLatin1Char('\n')).contains(QStringLiteral("sounds that clicks play")), ext);
            }
    }

    // In the show, a click on a shape with a click sound plays it through the effects' player (a test's output stands in for the audio device) and then does the
    // action: a sound alone keeps the slide, a jump moves on, a shape with no sound plays none; Enter on a tabbed-to shape does the same. Fails when off: yes (with the
    // sound not played, the counts stay 0; with the sound's own area left out, the click on the sound alone finds nothing).
    void clickOnAShapePlaysItsSound()
    {
        auto d = showDeck(2);
        Page &slide = *d->pages[0];
        slide.items.clear();
        const QByteArray wav = soundWav();
        const QString id = d->addMedia(wav, QStringLiteral("audio/wav"), QStringLiteral("wav"));
        QList<const Item *> boxes;
        for (int i = 0; i < 3; ++i) {
            auto box = std::make_shared<ShapeItem>();
            box->rect = QRectF(40, 40 + 150 * i, 200, 100);
            box->fill = Fill::solid(ColorRef::rgb(QColor(200, 60, 40)));
            box->hyperlink = i == 1 ? QStringLiteral("#next") : QString();
            if (i < 2) box->clickSoundMedia = id;
            slide.items.push_back(box);
            boxes << box.get();
        }
        // 0: a sound alone; 1: a sound and a jump to the next slide; 2: a jump with no sound.
        slide.items[2]->hyperlink = QStringLiteral("#last");
        LayoutCache cache;
        SlideShow show(d.get(), &cache, 0);
        show.resize(d->pageSize().toSize());
        int plays = 0;
        show.effectSounds()->setOutput([&plays, &wav](const EffectSounds::Request &r) { plays += r.kind == EffectSounds::Request::Kind::Play && r.bytes == wav ? 1 : 0; });
        QTest::mouseClick(&show, Qt::LeftButton, Qt::NoModifier, boxes[0]->bounds().center().toPoint());
        QCOMPARE(plays, 1);
        QCOMPARE(show.currentSlide(), 0);
        QTest::mouseClick(&show, Qt::LeftButton, Qt::NoModifier, boxes[2]->bounds().center().toPoint());
        QCOMPARE(plays, 1);
        show.goTo(0);
        QTest::mouseClick(&show, Qt::LeftButton, Qt::NoModifier, boxes[1]->bounds().center().toPoint());
        QCOMPARE(plays, 2);
        QTRY_COMPARE(show.currentSlide(), 1);
        // Tab to the shape with the sound alone, and Enter.
        show.goTo(0);
        show.setFocus();
        QTest::keyClick(&show, Qt::Key_Tab);
        QTest::keyClick(&show, Qt::Key_Return);
        QCOMPARE(plays, 3);
    }

    // The sound of a click that jumps begins after the jump (a jump stops the sounds that play): the last thing the output is asked is to play. Fails when off: yes (with the
    // sound started before the jump, the jump's stop comes last).
    void clickSoundBeginsAfterTheJump()
    {
        auto d = showDeck(2);
        Page &slide = *d->pages[0];
        slide.items.clear();
        const QString id = d->addMedia(soundWav(), QStringLiteral("audio/wav"), QStringLiteral("wav"));
        auto box = std::make_shared<ShapeItem>();
        box->rect = QRectF(40, 40, 200, 100);
        box->fill = Fill::solid(ColorRef::rgb(QColor(200, 60, 40)));
        box->hyperlink = QStringLiteral("#next");
        box->clickSoundMedia = id;
        slide.items.push_back(box);
        LayoutCache cache;
        SlideShow show(d.get(), &cache, 0);
        show.resize(d->pageSize().toSize());
        QStringList events;
        show.effectSounds()->setOutput([&events](const EffectSounds::Request &r) { events << (r.kind == EffectSounds::Request::Kind::Play ? QStringLiteral("play") : QStringLiteral("stop")); });
        QTest::mouseClick(&show, Qt::LeftButton, Qt::NoModifier, box->bounds().center().toPoint());
        QTRY_COMPARE(show.currentSlide(), 1);
        QCOMPARE(events.count(QStringLiteral("play")), 1);
        QVERIFY2(events.last() == QLatin1String("play"), qPrintable(events.join(QLatin1Char(' '))));
    }

    // A click sound plays only when the click's action goes ahead: not for a web link the person says no to, and not for a link that is refused (a program); a program or macro
    // that the file keeps on the shape is never run, and its sound does not play either. Fails when off: yes (with the sound played first, each of the refused clicks plays).
    void clickSoundPlaysOnlyWhenTheActionGoesAhead()
    {
        auto d = showDeck(2);
        Page &slide = *d->pages[0];
        slide.items.clear();
        const QString id = d->addMedia(soundWav(), QStringLiteral("audio/wav"), QStringLiteral("wav"));
        const QStringList links = {QStringLiteral("https://example.test/page"), QStringLiteral("C:\\tools\\Setup.EXE"), QString(), QString()};
        QList<const Item *> boxes;
        for (int i = 0; i < links.size(); ++i) {
            auto box = std::make_shared<ShapeItem>();
            box->rect = QRectF(40, 20 + 120 * i, 200, 100);
            box->fill = Fill::solid(ColorRef::rgb(QColor(200, 60, 40)));
            box->hyperlink = links[i];
            box->clickSoundMedia = id;
            if (i == 2) box->keptClick = QString(QChar(0x1F)) + QStringLiteral("<a:hlinkClick action=\"ppaction://program\"/>");
            if (i == 3) box->keptClick = QString(QChar(0x1F)) + QStringLiteral("<a:hlinkClick action=\"ppaction://macro?name=Run\"/>");
            slide.items.push_back(box);
            boxes << box.get();
        }
        LayoutCache cache;
        SlideShow show(d.get(), &cache, 0);
        show.resize(d->pageSize().toSize());
        int plays = 0, opened = 0, notices = 0;
        bool agree = false;
        show.effectSounds()->setOutput([&plays](const EffectSounds::Request &r) { plays += r.kind == EffectSounds::Request::Kind::Play ? 1 : 0; });
        show.setLinkPrompt([&agree](const QString &, bool) { return agree; });
        show.setLinkOpener([&opened](const QUrl &) { ++opened; });
        show.setLinkNotice([&notices](const QString &) { ++notices; });
        const QPoint web = boxes[0]->bounds().center().toPoint();
        QTest::mouseClick(&show, Qt::LeftButton, Qt::NoModifier, web);
        QCOMPARE(plays, 0);
        QCOMPARE(opened, 0);
        QTest::mouseClick(&show, Qt::LeftButton, Qt::NoModifier, boxes[1]->bounds().center().toPoint());
        QCOMPARE(notices, 1);
        QCOMPARE(plays, 0);
        QTest::mouseClick(&show, Qt::LeftButton, Qt::NoModifier, boxes[2]->bounds().center().toPoint());
        QTest::mouseClick(&show, Qt::LeftButton, Qt::NoModifier, boxes[3]->bounds().center().toPoint());
        QCOMPARE(plays, 0);
        agree = true;
        QTest::mouseClick(&show, Qt::LeftButton, Qt::NoModifier, web);
        QCOMPARE(opened, 1);
        QCOMPARE(plays, 1);
    }

    // A click sound is the shared sound parts' business: the sound parts are unpacked once however many shapes name a part that can't be used, and the total of all sounds is
    // bounded (a test lowers it). Fails when off: yes (with the bad part not remembered it is unpacked once for each shape; with the total not kept the second sound is kept).
    void clickSoundOfAnUnusablePartIsUnpackedOnce()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray wav = soundWav();
        for (const char *ext : {"pptx", "odp"}) {
            const QString good = dir.filePath(QStringLiteral("good.") + QLatin1String(ext));
            const QString bad = dir.filePath(QStringLiteral("bad.") + QLatin1String(ext));
            QVERIFY2(writeClickSoundFile(good, wav), ext);
            QVERIFY2(rewriteZipSounds(good, bad, wav, QByteArray(5000, '\0'), false), ext);
            SoundSeam seam;
            DeckWindow opened;
            opened.setNotifier([](const QString &, const QString &) {});
            QVERIFY2(opened.openFile(bad), ext);
            // (three shapes name the part; a .pptx takes any binary part for a sound, so only a .odp turns this one down)
            QCOMPARE(deck::gSoundPartsUnpacked.load(), 1);
            if (QLatin1String(ext) == QLatin1String("odp")) QVERIFY(opened.editor()->doc()->media.isEmpty());
        }
    }
    void clickSoundsTogetherAreBounded()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray one = soundWav(440), two = soundWav(660);
        for (const char *ext : {"pptx", "odp"}) {
            const QString path = dir.filePath(QStringLiteral("two.") + QLatin1String(ext));
            {
                DeckWindow w;
                w.resize(1200, 800);
                w.show();
                Editor *ed = w.editor();
                triggerSlide(ed, QString(), 2);
                const QStringList ids = {ed->doc()->addMedia(one, QStringLiteral("audio/wav"), QStringLiteral("wav")), ed->doc()->addMedia(two, QStringLiteral("audio/wav"), QStringLiteral("wav"))};
                for (int i = 0; i < 2; ++i) {
                    Item *box = const_cast<Item *>(itemNamed(*ed->doc(), QStringLiteral("Box %1").arg(i + 1)));
                    QVERIFY(box);
                    box->hyperlink = QStringLiteral("#next");
                    box->clickSoundMedia = ids[i];
                }
                w.setNotifier([](const QString &, const QString &) {});
                QVERIFY2(w.saveTo(path), ext);
            }
            SoundSeam seam(one.size() + one.size() / 2);
            QStringList told;
            DeckWindow opened;
            opened.setNotifier([&told](const QString &, const QString &text) { told << text; });
            QVERIFY2(opened.openFile(path), ext);
            Document *d = opened.editor()->doc();
            QCOMPARE(int(d->media.size()), 1);
            QCOMPARE(d->media.value(itemNamed(*d, QStringLiteral("Box 1"))->clickSoundMedia).bytes, one);
            QVERIFY2(itemNamed(*d, QStringLiteral("Box 2"))->clickSoundMedia.isEmpty(), ext);
            QVERIFY2(itemNamed(*d, QStringLiteral("Box 2"))->hyperlink == QLatin1String("#next"), ext);
        }
    }

    // A sound part with nothing in it is left out in both formats, the action kept. Fails when off: yes (with an empty part taken in, the shape has a sound).
    void clickSoundOfAnEmptyPartIsLeftOut()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray wav = soundWav();
        for (const char *ext : {"pptx", "odp"}) {
            const QString good = dir.filePath(QStringLiteral("good.") + QLatin1String(ext));
            const QString empty = dir.filePath(QStringLiteral("empty.") + QLatin1String(ext));
            QVERIFY2(writeClickSoundFile(good, wav), ext);
            QVERIFY2(rewriteZipSounds(good, empty, wav, QByteArray(), false), ext);
            DeckWindow opened;
            opened.setNotifier([](const QString &, const QString &) {});
            QVERIFY2(opened.openFile(empty), ext);
            Document *d = opened.editor()->doc();
            QVERIFY2(d->media.isEmpty(), ext);
            for (int i = 1; i <= 3; ++i) QVERIFY2(itemNamed(*d, QStringLiteral("Box %1").arg(i))->clickSoundMedia.isEmpty(), ext);
            QCOMPARE(itemNamed(*d, QStringLiteral("Box 1"))->hyperlink, QStringLiteral("#next"));
        }
    }

    // A file goes from one format to the other and back, and the sounds stay: one part, each shape's sound and action. Fails when off: yes (with either format's reader or
    // writer for click sounds off, the shapes lose them).
    void clickSoundSurvivesTheOtherFormat()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray wav = soundWav();
        const QStringList chain = {QStringLiteral("pptx"), QStringLiteral("odp"), QStringLiteral("pptx"), QStringLiteral("odp")};
        QString path = dir.filePath(QStringLiteral("a.pptx"));
        QVERIFY(writeClickSoundFile(path, wav));
        const QStringList links = {QStringLiteral("#next"), QString(), QStringLiteral("https://example.test/page")};
        for (int step = 1; step < chain.size(); ++step) {
            {
                DeckWindow w;
                w.setNotifier([](const QString &, const QString &) {});
                QVERIFY2(w.openFile(path), qPrintable(path));
                path = dir.filePath(QStringLiteral("step%1.%2").arg(step).arg(chain[step]));
                QVERIFY2(w.saveTo(path), qPrintable(path));
            }
            QCOMPARE(soundPartsIn(path, wav), 1);
            DeckWindow again;
            QVERIFY2(again.openFile(path), qPrintable(path));
            Document *d = again.editor()->doc();
            for (int i = 0; i < 3; ++i) {
                const Item *box = itemNamed(*d, QStringLiteral("Box %1").arg(i + 1));
                QVERIFY2(box, qPrintable(path));
                QCOMPARE(d->media.value(box->clickSoundMedia).bytes, wav);
                QCOMPARE(box->clickSoundName, QStringLiteral("tone.wav"));
                QCOMPARE(box->hyperlink, links[i]);
            }
        }
    }

    // One sound that a click and an animation effect both play is one part of the saved file, and neither loses it, in both formats. Fails when off: yes (with a second copy
    // made, the part count is 2; with the shared one dropped from either side, that side has none).
    void clickSoundSharedWithAnEffectIsStoredOnce()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray wav = soundWav();
        for (const char *ext : {"pptx", "odp"}) {
            const QString path = dir.filePath(QStringLiteral("shared.") + QLatin1String(ext));
            {
                DeckWindow w;
                w.resize(1200, 800);
                w.show();
                Editor *ed = w.editor();
                triggerSlide(ed, animTiming(animSteps({animFadeIn(10, 500), animFadeIn(11, 500), animFadeIn(12, 500)})));
                Page &page = *ed->doc()->pages[0];
                const QString id = ed->doc()->addMedia(wav, QStringLiteral("audio/wav"), QStringLiteral("wav"));
                deck::AnimSequence seq = deck::readAnimations(page, ed->doc());
                QCOMPARE(int(seq.effects.size()), 3);
                seq.effects[0].sound = deck::SoundKind::File;
                seq.effects[0].soundMedia = id;
                seq.effects[0].soundName = QStringLiteral("tone.wav");
                deck::setAnimations(*ed->doc(), page, seq);
                for (const char *name : {"Box 1", "Box 3"}) {
                    Item *box = const_cast<Item *>(itemNamed(*ed->doc(), QLatin1String(name)));
                    QVERIFY(box);
                    box->clickSoundMedia = id;
                    box->clickSoundName = QStringLiteral("tone.wav");
                }
                w.setNotifier([](const QString &, const QString &) {});
                QVERIFY2(w.saveTo(path), ext);
            }
            QCOMPARE(soundPartsIn(path, wav), 1);
            DeckWindow opened;
            QVERIFY2(opened.openFile(path), ext);
            Document *d = opened.editor()->doc();
            QCOMPARE(copiesOf(*d, wav), 1);
            QCOMPARE(soundsOfSlide(*d, 0), QList<QByteArray>({wav, QByteArray(), QByteArray()}));
            QCOMPARE(d->media.value(itemNamed(*d, QStringLiteral("Box 1"))->clickSoundMedia).bytes, wav);
            QCOMPARE(d->media.value(itemNamed(*d, QStringLiteral("Box 3"))->clickSoundMedia).bytes, wav);
            QVERIFY2(itemNamed(*d, QStringLiteral("Box 2"))->clickSoundMedia.isEmpty(), ext);
        }
    }

    // A shape pasted into another presentation does not keep a sound it cannot have (the file is not there): it acts as a shape with no sound. Pasted into the presentation it came
    // from, it keeps the sound. (A movie's file on a picture is not brought either.) Fails when off: yes (with the id kept, the pasted shape names a sound that is not there).
    void pasteIntoAnotherPresentationLeavesTheClickSoundOut()
    {
        struct Clip {
            QMimeData *kept = new QMimeData;
            Clip()
            {
                if (const QMimeData *now = QGuiApplication::clipboard()->mimeData())
                    for (const QString &f : now->formats()) kept->setData(f, now->data(f));
            }
            ~Clip() { QGuiApplication::clipboard()->setMimeData(kept); }
        } clip;
        DeckWindow from;
        from.resize(1200, 800);
        from.show();
        Editor *source = from.editor();
        triggerSlide(source, QString(), 1);
        const QString id = source->doc()->addMedia(soundWav(), QStringLiteral("audio/wav"), QStringLiteral("wav"));
        Item *box = const_cast<Item *>(itemNamed(*source->doc(), QStringLiteral("Box 1")));
        QVERIFY(box);
        box->clickSoundMedia = id;
        box->clickSoundName = QStringLiteral("tone.wav");
        const QString boxId = box->id;
        QGuiApplication::clipboard()->clear();
        source->select(boxId);
        source->copy();
        const int before = int(source->doc()->pages[0]->items.size());
        source->paste();
        QCOMPARE(int(source->doc()->pages[0]->items.size()), before + 1);
        QCOMPARE(source->doc()->pages[0]->items.back()->clickSoundMedia, id);
        DeckWindow other;
        other.resize(1200, 800);
        other.show();
        const int there = int(other.editor()->doc()->pages[0]->items.size());
        other.editor()->paste();
        QCOMPARE(int(other.editor()->doc()->pages[0]->items.size()), there + 1);
        const Item &pasted = *other.editor()->doc()->pages[0]->items.back();
        QVERIFY(pasted.clickSoundMedia.isEmpty());
        QVERIFY(pasted.clickSoundName.isEmpty());
    }

    // ---- sounds of effects: brought with a slide, capped per step, dropped when they fail (Nov 25 2026) ----

    // A presentation file of one slide with three effects (boxes 10, 11, and 12, a click step each): the first two play `wav`, the third has no sound.
    static bool writeSoundFile(const QString &path, const QByteArray &wav)
    {
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        Editor *ed = w.editor();
        triggerSlide(ed, animTiming(animSteps({animFadeIn(10, 500), animFadeIn(11, 500), animFadeIn(12, 500)})));
        Page &page = *ed->doc()->pages[0];
        const QString id = ed->doc()->addMedia(wav, QStringLiteral("audio/wav"), QStringLiteral("wav"));
        deck::AnimSequence seq = deck::readAnimations(page, ed->doc());
        if (seq.effects.size() != 3) return false;
        for (int i : {0, 1}) {
            seq.effects[i].sound = deck::SoundKind::File;
            seq.effects[i].soundMedia = id;
            seq.effects[i].soundName = QStringLiteral("tone.wav");
        }
        deck::setAnimations(*ed->doc(), page, seq);
        w.setNotifier([](const QString &, const QString &) {});
        return w.saveTo(path);
    }
    // What the effects of slide `n` play: each one's sound file (empty for none), in the order of the effects.
    static QList<QByteArray> soundsOfSlide(Document &d, int n)
    {
        QList<QByteArray> out;
        if (n < 0 || n >= d.pages.size()) return out;
        const deck::AnimSequence seq = deck::readAnimations(*d.pages[n], &d);
        for (const deck::Anim &a : seq.effects) out << (a.sound == deck::SoundKind::File ? d.media.value(a.soundMedia).bytes : QByteArray());
        return out;
    }
    // How many times the show of slide `n` asks its output to play `wav` when its three click steps are played through.
    static int playsOfSlide(Document *d, int n, const QByteArray &wav)
    {
        LayoutCache cache;
        SlideShow show(d, &cache, n);
        show.resize(640, 360);
        int plays = 0;
        show.effectSounds()->setOutput([&plays, &wav](const EffectSounds::Request &r) { plays += r.kind == EffectSounds::Request::Kind::Play && r.bytes == wav ? 1 : 0; });
        for (int k = 0; k < 3; ++k) {
            show.next();
            show.playStepTo(10000);
        }
        return plays;
    }
    static int copiesOf(const Document &d, const QByteArray &wav)
    {
        int n = 0;
        for (const MediaData &m : d.media) n += m.bytes == wav ? 1 : 0;
        return n;
    }
    // The saved file's parts that hold exactly `wav`, and the saved slide's names for them.
    static int soundPartsIn(const QString &path, const QByteArray &wav)
    {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) return -1;
        QMap<QString, QByteArray> zip;
        QString err;
        if (!readZip(file.readAll(), zip, &err)) return -1;
        int n = 0;
        for (auto it = zip.cbegin(); it != zip.cend(); ++it) n += it.value() == wav ? 1 : 0;
        return n;
    }

    // A slide brought from another presentation with Reuse Slides brings the sounds of its effects: the effects play them in the show, they are stored once, the
    // same slide brought twice stores them once, one undo takes slide and sounds away, and after Save and Open the effects (all three) still have them.
    // Fails when off: yes (with the sounds not brought, the saved file loses the slide's whole animation).
    void reuseBringsTheSoundsOfEffects()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray wav = soundWav();
        const QString source = dir.filePath(QStringLiteral("source.pptx"));
        QVERIFY(writeSoundFile(source, wav));
        for (const bool keep : {false, true}) {
            DeckWindow w;
            w.resize(1200, 800);
            w.show();
            w.setNotifier([](const QString &, const QString &) {});
            Editor *ed = w.editor();
            Document *doc = ed->doc();
            ed->undoStack()->clear();
            w.showReusePane();
            QVERIFY(w.reusePane()->open(source));
            QCOMPARE(copiesOf(*doc, wav), 0);
            w.reuseSlide(0, keep);
            QCOMPARE(int(doc->pages.size()), 2);
            QCOMPARE(soundsOfSlide(*doc, 1), QList<QByteArray>({wav, wav, QByteArray()}));
            QCOMPARE(copiesOf(*doc, wav), 1);
            QCOMPARE(playsOfSlide(doc, 1, wav), 2);
            // The same slide again: the sound is stored once, and both slides play it.
            w.reuseSlide(0, keep);
            QCOMPARE(int(doc->pages.size()), 3);
            QCOMPARE(copiesOf(*doc, wav), 1);
            QCOMPARE(soundsOfSlide(*doc, 2), QList<QByteArray>({wav, wav, QByteArray()}));
            // Saved and opened through the window: nothing is lost.
            const QString saved = dir.filePath(QStringLiteral("reused.pptx"));
            QVERIFY(w.saveTo(saved));
            QCOMPARE(soundPartsIn(saved, wav), 1);
            {
                DeckWindow second;
                QVERIFY(second.openFile(saved));
                Document *opened = second.editor()->doc();
                QCOMPARE(int(opened->pages.size()), 3);
                for (int n : {1, 2}) {
                    QCOMPARE(soundsOfSlide(*opened, n), QList<QByteArray>({wav, wav, QByteArray()}));
                    QCOMPARE(playsOfSlide(opened, n, wav), 2);
                }
            }
            // One undo takes the last slide away; the other still has its sound. Another takes that one and the sound with it.
            ed->undo();
            QCOMPARE(int(doc->pages.size()), 2);
            QCOMPARE(copiesOf(*doc, wav), 1);
            ed->undo();
            QCOMPARE(int(doc->pages.size()), 1);
            // (a presentation holds on to its media while it is open, as for pictures: what undo takes away is what the saved file keeps)
            const QString undone = dir.filePath(QStringLiteral("undone.pptx"));
            QVERIFY(w.saveTo(undone));
            QCOMPARE(soundPartsIn(undone, wav), 0);
            ed->redo();
            QCOMPARE(copiesOf(*doc, wav), 1);
            QCOMPARE(soundsOfSlide(*doc, 1), QList<QByteArray>({wav, wav, QByteArray()}));
        }
    }

    // Slides copied and pasted from one presentation to another (the slide list's own copy and paste) bring their sounds the same way: pasted twice, one stored copy;
    // saved and opened, the effects play. Fails when off: yes (with the sounds not brought, the pasted slide has no sound and the saved file no animation).
    void pasteBringsTheSoundsOfEffects()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray wav = soundWav();
        const QString source = dir.filePath(QStringLiteral("source.pptx"));
        QVERIFY(writeSoundFile(source, wav));
        // (what was on the clipboard is put back at the end)
        struct Clip {
            QMimeData *kept = new QMimeData;
            Clip()
            {
                if (const QMimeData *now = QGuiApplication::clipboard()->mimeData())
                    for (const QString &f : now->formats()) kept->setData(f, now->data(f));
            }
            ~Clip() { QGuiApplication::clipboard()->setMimeData(kept); }
        } clip;
        DeckWindow from;
        from.resize(1200, 800);
        from.show();
        QVERIFY(from.openFile(source));
        QGuiApplication::clipboard()->clear();
        from.slideSorter()->select({0}, 0);
        from.slideSorter()->copySelected();
        QVERIFY(deck::slidesOnClipboard());
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        w.setNotifier([](const QString &, const QString &) {});
        Editor *ed = w.editor();
        Document *doc = ed->doc();
        ed->undoStack()->clear();
        QCOMPARE(copiesOf(*doc, wav), 0);
        w.slideSorter()->pasteSlides(true);
        w.slideSorter()->pasteSlides(true);
        QCOMPARE(int(doc->pages.size()), 3);
        QCOMPARE(copiesOf(*doc, wav), 1);
        for (int n : {1, 2}) QCOMPARE(soundsOfSlide(*doc, n), QList<QByteArray>({wav, wav, QByteArray()}));
        const QString saved = dir.filePath(QStringLiteral("pasted.pptx"));
        QVERIFY(w.saveTo(saved));
        QCOMPARE(soundPartsIn(saved, wav), 1);
        DeckWindow second;
        QVERIFY(second.openFile(saved));
        for (int n : {1, 2}) {
            QCOMPARE(soundsOfSlide(*second.editor()->doc(), n), QList<QByteArray>({wav, wav, QByteArray()}));
            QCOMPARE(playsOfSlide(second.editor()->doc(), n, wav), 2);
        }
        ed->undo();
        ed->undo();
        QCOMPARE(int(doc->pages.size()), 1);
        const QString undone = dir.filePath(QStringLiteral("undone.pptx"));
        QVERIFY(w.saveTo(undone));
        QCOMPARE(soundPartsIn(undone, wav), 0);
    }

    // A sound that can't come with a slide (the presentation has no room, or it is larger than the sound of an effect may be) is taken out of its effect alone: the
    // effects stay (the saved file keeps all three), and the person is told. Fails when off: yes (with the sound left named, the saved file drops the animation).
    void reuseLeavesOutASoundThatCannotCome()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray wav = soundWav();
        const QString source = dir.filePath(QStringLiteral("source.pptx"));
        QVERIFY(writeSoundFile(source, wav));
        struct Limit {
            explicit Limit(qint64 n) { deck::setMediaByteLimit(n); }
            ~Limit() { deck::setMediaByteLimit(0); }
        };
        {
            // No room: the presentation may keep only a few bytes of media.
            Limit limit(10);
            DeckWindow w;
            w.resize(1200, 800);
            w.show();
            QStringList told;
            w.setNotifier([&told](const QString &, const QString &text) { told << text; });
            w.showReusePane();
            QVERIFY(w.reusePane()->open(source));
            w.reuseSlide(0, false);
            QCOMPARE(int(w.editor()->doc()->pages.size()), 2);
            QCOMPARE(copiesOf(*w.editor()->doc(), wav), 0);
            QCOMPARE(told, QStringList({QStringLiteral("Sounds of animation effects that don't fit in this presentation were left out.")}));
            QCOMPARE(soundsOfSlide(*w.editor()->doc(), 1), QList<QByteArray>({QByteArray(), QByteArray(), QByteArray()}));
            const QString saved = dir.filePath(QStringLiteral("noroom.pptx"));
            QVERIFY(w.saveTo(saved));
            DeckWindow second;
            QVERIFY(second.openFile(saved));
            QCOMPARE(int(deck::readAnimations(*second.editor()->doc()->pages[1], second.editor()->doc()).effects.size()), 3);
        }
        {
            // Larger than a sound of an effect may be (the source holds it as a sound of a movie, say): the slide's other effects, and another sound, stay.
            auto src = showDeck(1);
            Page &slide = *src->pages[0];
            numberShowShapes(slide);
            QByteArray big = wav;
            big.resize(int(deck::kMaxEffectSoundBytes) + 1);
            const QString bigId = src->addMedia(big, QStringLiteral("audio/wav"), QStringLiteral("wav"));
            const QString smallId = src->addMedia(wav, QStringLiteral("audio/wav"), QStringLiteral("wav"));
            slide.props[QStringLiteral("timingXml")] = namespacesForSounds(animTiming(animSteps({withSub(animFadeIn(2, 500), soundNode(bigId)), withSub(animFadeIn(3, 500), soundNode(smallId))})));
            auto dest = showDeck(1);
            QStringList notes;
            QCOMPARE(deck::insertSlideFrom(*dest, 1, *src, 0, false, &notes), 1);
            QCOMPARE(int(notes.size()), 1);
            QCOMPARE(copiesOf(*dest, big), 0);
            QCOMPARE(copiesOf(*dest, wav), 1);
            deck::AnimSequence seq = deck::readAnimations(*dest->pages[1], dest.get());
            QCOMPARE(int(seq.effects.size()), 2);
            QCOMPARE(seq.effects[0].sound, deck::SoundKind::None);
            QCOMPARE(seq.effects[1].sound, deck::SoundKind::File);
            QCOMPARE(dest->media.value(seq.effects[1].soundMedia).bytes, wav);
            // A sound the timing names that the slide's presentation does not hold at all goes the same way.
            slide.props[QStringLiteral("timingXml")] = namespacesForSounds(animTiming(animSteps({withSub(animFadeIn(2, 500), soundNode(QStringLiteral("nothere")))})));
            notes.clear();
            QCOMPARE(deck::insertSlideFrom(*dest, 2, *src, 0, false, &notes), 2);
            QCOMPARE(int(notes.size()), 1);
            QCOMPARE(int(deck::readAnimations(*dest->pages[2], dest.get()).effects.size()), 1);
        }
    }

    // A hostile slide naming 5,000 distinct sounds brings at most 64 of them (the rest are left out of their effects, the note is shown once), and finding what is
    // stored costs the sounds of one size only: counted compares stay under 64 times the stored sounds of that size. Fails when off: yes (with the cap at 5,000 the
    // presentation gets 5,000 sounds and the compares reach 500,000).
    void aSlideBringsAtMostSixtyFourSounds()
    {
        auto src = showDeck(1);
        Page &slide = *src->pages[0];
        numberShowShapes(slide);
        QStringList effects;
        for (int i = 0; i < 5000; ++i) {
            const QString id = QStringLiteral("s%1").arg(i);
            src->media.insert(id, MediaData{QByteArray::number(100000 + i), QStringLiteral("audio/wav"), QStringLiteral("wav")});
            effects << withSub(animFadeIn(2, 100, "withEffect"), soundNode(id));
        }
        slide.props[QStringLiteral("timingXml")] = namespacesForSounds(animTiming(animStep({animGroup(0, effects)})));
        auto dest = showDeck(1);
        for (int i = 0; i < 100; ++i) dest->addMedia(QByteArray::number(900000 + i), QStringLiteral("audio/wav"), QStringLiteral("wav"));
        int compares = 0;
        deck::setSoundCompareCounter(&compares);
        QStringList notes;
        const int made = deck::insertSlideFrom(*dest, 1, *src, 0, false, &notes);
        deck::setSoundCompareCounter(nullptr);
        QCOMPARE(made, 1);
        QCOMPARE(notes, QStringList({QStringLiteral("Sounds of animation effects that don't fit in this presentation were left out.")}));
        QCOMPARE(int(dest->media.size()), 100 + deck::kMostBroughtSounds);
        QCOMPARE(int(deck::timingSoundIds(dest->pages[1]->props.value(QStringLiteral("timingXml")).toString()).size()), int(deck::kMostBroughtSounds));
        QVERIFY(compares <= deck::kMostBroughtSounds * (100 + deck::kMostBroughtSounds));
    }

    // Two effects naming sounds "1" and "11" each keep their own sound after the bring (an id is found where it is remapped, so none is copied and left naming the
    // source). Fails when off: yes (with an id the finder misses, the effect keeps naming the source's id and has no sound).
    void idsThatBeginAlikeEachKeepTheirSound()
    {
        auto src = showDeck(1);
        Page &slide = *src->pages[0];
        numberShowShapes(slide);
        const QByteArray one = soundWav(440), eleven = soundWav(880);
        src->media.insert(QStringLiteral("1"), MediaData{one, QStringLiteral("audio/wav"), QStringLiteral("wav")});
        src->media.insert(QStringLiteral("11"), MediaData{eleven, QStringLiteral("audio/wav"), QStringLiteral("wav")});
        slide.props[QStringLiteral("timingXml")] = namespacesForSounds(animTiming(animSteps({withSub(animFadeIn(2, 500), soundNode(QStringLiteral("1"))), withSub(animFadeIn(3, 500), soundNode(QStringLiteral("11")))})));
        auto dest = showDeck(1);
        QStringList notes;
        QCOMPARE(deck::insertSlideFrom(*dest, 1, *src, 0, false, &notes), 1);
        QVERIFY(notes.isEmpty());
        const deck::AnimSequence seq = deck::readAnimations(*dest->pages[1], dest.get());
        QCOMPARE(int(seq.effects.size()), 2);
        QCOMPARE(dest->media.value(seq.effects[0].soundMedia).bytes, one);
        QCOMPARE(dest->media.value(seq.effects[1].soundMedia).bytes, eleven);
        QCOMPARE(int(dest->media.size()), 2);
    }

    // A slide duplicated inside one presentation, and the slides after a reorder, keep the sounds of their effects (the same sound, stored once); saved and opened,
    // they play. Fails when off: no (a guard: the copies name sounds that are in the same presentation).
    void duplicateKeepsTheSoundsOfEffects()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray wav = soundWav();
        const QString source = dir.filePath(QStringLiteral("source.pptx"));
        QVERIFY(writeSoundFile(source, wav));
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        QVERIFY(w.openFile(source));
        w.setNotifier([](const QString &, const QString &) {});
        Document *doc = w.editor()->doc();
        w.duplicateSlide();
        QCOMPARE(int(doc->pages.size()), 2);
        QCOMPARE(copiesOf(*doc, wav), 1);
        // The slides trade places (as moving one to another section does: the same presentation, so the same sounds).
        QList<int> order{1, 0};
        std::swap(doc->pages[0], doc->pages[1]);
        deck::slidesReordered(*doc, order, {1});
        const QString saved = dir.filePath(QStringLiteral("duplicated.pptx"));
        QVERIFY(w.saveTo(saved));
        QCOMPARE(soundPartsIn(saved, wav), 1);
        DeckWindow second;
        QVERIFY(second.openFile(saved));
        for (int n : {0, 1}) {
            QCOMPARE(soundsOfSlide(*second.editor()->doc(), n), QList<QByteArray>({wav, wav, QByteArray()}));
            QCOMPARE(playsOfSlide(second.editor()->doc(), n, wav), 2);
        }
    }

    // At most EffectSounds::kMostTogether sounds play at the same time, however many its effects name: 2,000 cues at one moment make 8 requests to the output, the rest
    // are skipped and counted (never kept for later), and a cue that comes when one has ended plays. Fails when off: yes (with no limit 2,000 sounds are asked for).
    void stepStartsAtMostEightSounds()
    {
        auto d = showDeck(1);
        Page &slide = *d->pages[0];
        numberShowShapes(slide);
        const QString one = d->addMedia(soundWav(), QStringLiteral("audio/wav"), QStringLiteral("wav"));
        QStringList effects;
        for (int i = 0; i < 2000; ++i) effects << withSub(animFadeIn(2, 100, "withEffect"), soundNode(one));
        slide.props[QStringLiteral("timingXml")] = namespacesForSounds(animTiming(animStep({animGroup(0, effects)})));
        const deck::Timeline tl = deck::playableTimeline(slide);
        int cues = 0;
        for (const deck::SoundCue &c : deck::soundCuesBetween(tl.steps[0], -1, 0)) cues += c.kind == deck::SoundKind::File ? 1 : 0;
        QVERIFY(cues > 1000);   // (what a slide may hold is capped where it is read; the count here is what the step really has)
        LayoutCache cache;
        SlideShow show(d.get(), &cache, 0);
        show.resize(640, 360);
        int plays = 0;
        show.effectSounds()->setOutput([&plays](const EffectSounds::Request &r) { plays += r.kind == EffectSounds::Request::Kind::Play ? 1 : 0; });
        show.next();
        show.playStepTo(10000);
        QCOMPARE(plays, int(EffectSounds::kMostTogether));
        QCOMPARE(show.effectSounds()->skipped(), cues - int(EffectSounds::kMostTogether));
        QCOMPARE(show.effectSounds()->playing(), 0);   // (the seam made no players)
        // A cue the step skipped is not kept for later; the next step counts from nothing.
        EffectSounds sounds(d.get());
        int asked = 0;
        sounds.setOutput([&asked](const EffectSounds::Request &r) { asked += r.kind == EffectSounds::Request::Kind::Play ? 1 : 0; });
        const deck::SoundCue cue{deck::SoundKind::File, one, 0};
        for (int i = 0; i < 2000; ++i) sounds.cue(cue);
        QCOMPARE(asked, 8);
        QCOMPARE(sounds.skipped(), 1992);
        sounds.beginStep();
        sounds.cue(cue);
        QCOMPARE(asked, 8);   // (8 still play)
        sounds.outputEnded();
        sounds.cue(cue);
        QCOMPARE(asked, 9);
    }

    // A step with 10 sounds spaced over time, each ended before the next, plays all 10; a step starts at most 64 however far apart, and 8 play together. Fails when off:
    // yes (with 8 started in a step as a whole, only 8 of the 10 play).
    void soundsSpacedOverTimeAllPlay()
    {
        auto d = showDeck(1);
        const QString one = d->addMedia(soundWav(), QStringLiteral("audio/wav"), QStringLiteral("wav"));
        EffectSounds sounds(d.get());
        int asked = 0;
        sounds.setOutput([&asked](const EffectSounds::Request &r) { asked += r.kind == EffectSounds::Request::Kind::Play ? 1 : 0; });
        const deck::SoundCue cue{deck::SoundKind::File, one, 0};
        sounds.beginStep();
        for (int i = 0; i < 10; ++i) {
            sounds.cue(cue);
            sounds.outputEnded();
        }
        QCOMPARE(asked, 10);
        QCOMPARE(sounds.skipped(), 0);
        for (int i = 0; i < 100; ++i) {
            sounds.cue(cue);
            sounds.outputEnded();
        }
        QCOMPARE(asked, 64);
        QCOMPARE(sounds.skipped(), 46);
        sounds.beginStep();
        sounds.cue(cue);
        QCOMPARE(asked, 65);
    }

    // A sound that can't be played does not stay: its player is dropped, and none is left playing (counted: no decoder was started for it). Fails when off: yes (the
    // player stays in the list of what plays).
    void aSoundThatFailsIsDropped()
    {
        auto d = showDeck(1);
        const QString bad = d->addMedia("these words are no sound at all", QStringLiteral("audio/wav"), QStringLiteral("wav"));
        EffectSounds sounds(d.get());
        const int decoders = MediaPlayback::decoders();
        sounds.cue({deck::SoundKind::File, bad, 0});
        QCOMPARE(sounds.playing(), 0);
        QCOMPARE(sounds.failedPlayers(), 1);
        QCOMPARE(MediaPlayback::decoders(), decoders);
        sounds.cue({deck::SoundKind::File, bad, 0});
        QCOMPARE(sounds.failedPlayers(), 2);
        QCOMPARE(sounds.playing(), 0);
        sounds.stopAll();
    }

    // Setting a sound on an effect and removing it are each one step of Undo: undone, the saved file is the same bytes as before the step (the parts of the
    // package compared). Fails when off: no (a guard on the undo of the sound).
    void undoOfASoundRestoresTheSavedParts()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        w.setNotifier([](const QString &, const QString &) {});
        Editor *ed = w.editor();
        triggerSlide(ed, animTiming(animSteps({animFadeIn(10, 500), animFadeIn(11, 500)})));
        const QByteArray wav = soundWav();
        auto partsAfterSave = [&](const QString &name) {
            QMap<QString, QByteArray> zip;
            const QString path = dir.filePath(name);
            QFile file(path);
            QString err;
            if (!w.saveTo(path) || !file.open(QIODevice::ReadOnly) || !readZip(file.readAll(), zip, &err)) return QMap<QString, QByteArray>();
            for (const char *volatilePart : {"docProps/core.xml", "docProps/app.xml"}) zip.remove(QLatin1String(volatilePart));   // (times and counts)
            return zip;
        };
        const QMap<QString, QByteArray> plain = partsAfterSave(QStringLiteral("plain.pptx"));
        QVERIFY(!plain.isEmpty());
        ed->undoStack()->clear();
        // Set the sound as the window does: its file is chosen and kept, and the effect is edited in one step.
        ed->beginChange(QStringLiteral("Effect Options"));
        deck::Anim chosen;
        const QString path = dir.filePath(QStringLiteral("tone.wav"));
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(wav);
        f.close();
        QVERIFY(w.chooseEffectSound(&chosen, path));
        deck::AnimSequence seq = deck::readAnimations(*ed->doc()->pages[0], ed->doc());
        seq.effects[0].sound = chosen.sound;
        seq.effects[0].soundMedia = chosen.soundMedia;
        seq.effects[0].soundName = chosen.soundName;
        deck::setAnimations(*ed->doc(), *ed->doc()->pages[0], seq);
        ed->endChange();
        const QMap<QString, QByteArray> withSound = partsAfterSave(QStringLiteral("with.pptx"));
        QVERIFY(withSound != plain);
        QCOMPARE(copiesOf(*ed->doc(), wav), 1);
        // Remove it, in a step of its own.
        ed->beginChange(QStringLiteral("Effect Options"));
        seq = deck::readAnimations(*ed->doc()->pages[0], ed->doc());
        seq.effects[0].sound = deck::SoundKind::None;
        seq.effects[0].soundMedia.clear();
        seq.effects[0].soundName.clear();
        deck::setAnimations(*ed->doc(), *ed->doc()->pages[0], seq);
        ed->endChange();
        const QMap<QString, QByteArray> removed = partsAfterSave(QStringLiteral("removed.pptx"));
        QCOMPARE(soundPartsIn(dir.filePath(QStringLiteral("removed.pptx")), wav), 0);
        ed->undo();   // the removal: the sound is back, the same parts as before it
        QCOMPARE(partsAfterSave(QStringLiteral("again.pptx")), withSound);
        ed->undo();   // the setting: the same parts as before it
        QCOMPARE(partsAfterSave(QStringLiteral("back.pptx")), plain);
        ed->redo();
        QCOMPARE(partsAfterSave(QStringLiteral("redone.pptx")), withSound);
        ed->redo();
        QCOMPARE(partsAfterSave(QStringLiteral("redone2.pptx")), removed);
    }

    // A timing a file makes hostile is read within limits and never rewritten: one with more effects than a slide could have, and
    // one that nests its effects deeper than any program does, are shown as far as they can be and not changed.
    void animationEditReadsHostileTiming()
    {
        auto d = editDeck();
        Page &slide = *d->pages[0];
        QStringList many;
        for (int i = 0; i < 2600; ++i) many << animFadeIn(3, 100);
        slide.props[QStringLiteral("timingXml")] = animTiming(animSteps(many));
        deck::AnimSequence seq;
        const qint64 readBefore = deck::animationEffectsReadForTest();
        seq = deck::readAnimations(slide);
        // Counted: the effects are read as far as a sequence holds (2,000), not all 2,600, and once.
        QCOMPARE(deck::animationEffectsReadForTest() - readBefore, qint64(2000));
        QVERIFY(!seq.editable);
        QCOMPARE(int(seq.effects.size()), 2000);
        // Nested thirty deep, the effect is not found by the editing reader, which then does not rewrite the timing.
        QString nested = animFadeIn(3, 100);
        for (int i = 0; i < 30; ++i) nested = animGroup(0, {nested});
        slide.props[QStringLiteral("timingXml")] = animTiming(animStep({nested}));
        seq = deck::readAnimations(slide);
        QVERIFY(!seq.editable);
        // Garbage is nothing, and a timing with no sequence is none.
        slide.props[QStringLiteral("timingXml")] = QStringLiteral("<p:timing xmlns:p=\"http://schemas.openxmlformats.org/presentationml/2006/main\"><p:tnLst/></p:timing>");
        QVERIFY(deck::readAnimations(slide).effects.isEmpty());
        QVERIFY(deck::readAnimations(slide).editable);
        slide.props[QStringLiteral("timingXml")] = QStringLiteral("<p:timing");
        QVERIFY(deck::readAnimations(slide).effects.isEmpty());
        QVERIFY(!deck::readAnimations(slide).editable);   // never an empty sequence that an edit would write over it
    }

    static const QString animMainNs() { return QStringLiteral("http://schemas.openxmlformats.org/presentationml/2006/main"); }

    // A timing of one click step holding the effects (written as XML text), the way a file lays it out; the ids come last in each time node, which a file may do.
    static QString animBareTiming(const QString &effects, const QString &around = QString(), const QString &before = QString(), const QString &after = QString())
    {
        return animXml("<p:timing xmlns:p='http://schemas.openxmlformats.org/presentationml/2006/main'><p:tnLst><p:par><p:cTn dur='indefinite' restart='never' nodeType='tmRoot' id='1'><p:childTnLst>")
            + before + animXml("<p:seq concurrent='1' nextAc='seek'><p:cTn dur='indefinite' nodeType='mainSeq' id='2'><p:childTnLst><p:par><p:cTn fill='hold' id='3'><p:stCondLst><p:cond delay='indefinite'/></p:stCondLst>"
                               "<p:childTnLst><p:par><p:cTn fill='hold' id='4'><p:stCondLst><p:cond delay='0'/></p:stCondLst><p:childTnLst>")
            + effects + animXml("</p:childTnLst></p:cTn></p:par></p:childTnLst></p:cTn></p:par></p:childTnLst></p:cTn></p:seq>") + after
            + animXml("</p:childTnLst></p:cTn></p:par></p:tnLst>") + around + animXml("</p:timing>");
    }

    // An effect JeffDeck has no kind for (preset 77), on shape `spid`, its time nodes numbered from `id`, the id the last attribute of each.
    static QString animUnknownEffect(int spid, int id)
    {
        return animXml("<p:par><p:cTn presetID='77' presetClass='entr' presetSubtype='0' fill='hold' grpId='0' nodeType='clickEffect' id='%1'><p:stCondLst><p:cond delay='0'/></p:stCondLst><p:childTnLst>"
                       "<p:set><p:cBhvr><p:cTn dur='1' fill='hold' id='%2'><p:stCondLst><p:cond delay='0'/></p:stCondLst></p:cTn><p:tgtEl><p:spTgt spid='%4'/></p:tgtEl><p:attrNameLst><p:attrName>style.visibility</p:attrName></p:attrNameLst></p:cBhvr><p:to><p:strVal val='visible'/></p:to></p:set>"
                       "<p:animEffect transition='in' filter='wheel(1)'><p:cBhvr><p:cTn dur='2000' id='%3'/><p:tgtEl><p:spTgt spid='%4'/></p:tgtEl></p:cBhvr></p:animEffect>"
                       "</p:childTnLst></p:cTn></p:par>").arg(id).arg(id + 1).arg(id + 2).arg(spid);
    }

    // Writing a slide's animations back gives each time node an id of its own, a kept effect's too, whatever order a file wrote its attributes in.
    void animationEditNumbersTimeNodesOnce()
    {
        auto d = editDeck(2);
        Page &slide = *d->pages[0];
        slide.props[QStringLiteral("timingXml")] = animBareTiming(animUnknownEffect(10, 5));
        QVERIFY2(animIdProblem(slide.props.value(QStringLiteral("timingXml")).toString()).isEmpty(), "the timing a file has is sound");
        deck::AnimSequence seq = deck::readAnimations(slide);
        QCOMPARE(int(seq.effects.size()), 1);
        QVERIFY(seq.effects[0].custom());
        // Written again as it is, and with an effect added to it: the ids are all different.
        deck::setAnimations(*d, slide, seq);
        QString xml = slide.props.value(QStringLiteral("timingXml")).toString();
        QVERIFY2(animIdProblem(xml).isEmpty(), qPrintable(animIdProblem(xml)));
        QVERIFY(xml.contains(QStringLiteral("presetID=\"77\"")) && xml.contains(QStringLiteral("filter=\"wheel(1)\"")));
        seq.add(deck::makeAnim(QStringLiteral("entr.fade"), 11));
        seq.add(deck::makeAnim(QStringLiteral("entr.fly"), 3));
        deck::setAnimations(*d, slide, seq);
        xml = slide.props.value(QStringLiteral("timingXml")).toString();
        QVERIFY2(animIdProblem(xml).isEmpty(), qPrintable(animIdProblem(xml)));
        QCOMPARE(int(deck::readAnimations(slide).effects.size()), 3);
        // Two kept effects, one after the other, and a start that refers to a time node of its own.
        QString second = animUnknownEffect(11, 5).replace(QStringLiteral("<p:cond delay=\"0\"/></p:stCondLst><p:childTnLst><p:set>"),
                                                          QStringLiteral("<p:cond evt=\"onBegin\" delay=\"0\"><p:tn val=\"6\"/></p:cond></p:stCondLst><p:childTnLst><p:set>"));
        slide.props[QStringLiteral("timingXml")] = animBareTiming(animUnknownEffect(10, 5) + second.replace(QStringLiteral("id=\"5\""), QStringLiteral("id=\"8\"")).replace(QStringLiteral("id=\"6\""), QStringLiteral("id=\"9\""))
                                                                  .replace(QStringLiteral("id=\"7\""), QStringLiteral("id=\"10\"")).replace(QStringLiteral("<p:tn val=\"6\"/>"), QStringLiteral("<p:tn val=\"9\"/>")));
        QVERIFY2(animIdProblem(slide.props.value(QStringLiteral("timingXml")).toString()).isEmpty(), qPrintable(animIdProblem(slide.props.value(QStringLiteral("timingXml")).toString())));
        seq = deck::readAnimations(slide);
        QCOMPARE(int(seq.effects.size()), 2);
        deck::setAnimations(*d, slide, seq);
        xml = slide.props.value(QStringLiteral("timingXml")).toString();
        QVERIFY2(animIdProblem(xml).isEmpty(), qPrintable(animIdProblem(xml)));   // the reference follows its node to the new number
    }

    // What a timing holds beside its main sequence (a movie's or sound's node, a sequence that waits for a click) is written back
    // just as it was, in its place, with its own ids; the main sequence takes the numbers it leaves.
    void animationEditKeepsMediaNodesAsWritten()
    {
        auto d = editDeck(2);
        Page &slide = *d->pages[0];
        const QString video = QStringLiteral("<p:video><p:cMediaNode vol=\"80000\" numSld=\"1\" showWhenStopped=\"0\"><p:cTn id=\"9\" fill=\"hold\" display=\"0\"><p:stCondLst><p:cond delay=\"indefinite\"/>"
                                             "<p:cond evt=\"onBegin\" delay=\"0\"><p:tn val=\"2\"/></p:cond></p:stCondLst><p:endCondLst><p:cond evt=\"onStopAudio\" delay=\"0\"><p:tgtEl><p:sldTgt/></p:tgtEl></p:cond></p:endCondLst></p:cTn>"
                                             "<p:tgtEl><p:spTgt spid=\"10\"/></p:tgtEl></p:cMediaNode></p:video>");
        const QString audio = QString::fromUtf8("<p:audio isNarration=\"1\" descr=\"caf\u00E9 \u2603 &amp; \U0001F600 &#x41;\"><p:cMediaNode vol=\"80000\" numSld=\"3\" showWhenStopped=\"0\"><p:cTn id=\"6\" repeatCount=\"indefinite\" fill=\"hold\" display=\"0\">"
                                                "<p:stCondLst><p:cond delay=\"indefinite\"/></p:stCondLst></p:cTn><p:tgtEl><p:spTgt spid=\"11\"/></p:tgtEl></p:cMediaNode></p:audio>");
        slide.props[QStringLiteral("timingXml")] = animBareTiming(animFadeIn(3, 500), QString(), video, audio);
        deck::AnimSequence seq = deck::readAnimations(slide);
        QVERIFY(seq.editable);
        QCOMPARE(int(seq.effects.size()), 1);
        QCOMPARE(int(seq.kept.size()), 2);
        seq.add(deck::makeAnim(QStringLiteral("entr.fly"), 10));
        deck::setAnimations(*d, slide, seq);
        const QString xml = slide.props.value(QStringLiteral("timingXml")).toString();
        QVERIFY(xml.contains(video));   // byte for byte
        QVERIFY(xml.contains(audio));
        const qsizetype v = xml.indexOf(video), m = xml.indexOf(QStringLiteral("nodeType=\"mainSeq\"")), a = xml.indexOf(audio);
        QVERIFY(v > 0 && m > v && a > m);   // in the places they had
        QVERIFY2(animIdProblem(xml).isEmpty(), qPrintable(animIdProblem(xml)));
        QCOMPARE(int(deck::readAnimations(slide).effects.size()), 2);
        // When the file is saved with some effects dropped for shapes that are gone, they stay too.
        int dropped = 0;
        const QString saved = deck::timingForSave(*d, slide, [](int shape) { return shape != 3; }, &dropped);
        QCOMPARE(dropped, 1);
        QVERIFY(saved.contains(video) && saved.contains(audio));
        QVERIFY2(animIdProblem(saved).isEmpty(), qPrintable(animIdProblem(saved)));
    }

    // A frame the slide has but JeffDeck has no object for (a diagram kept as written) and a table are shapes an effect can be on; an
    // edit keeps their effects, and a chart or a table read from a file carries the number the file gave it.
    void animationEditKeepsEffectsOnFramesAndTables()
    {
        auto d = editDeck(1);
        Page &slide = *d->pages[0];
        auto table = std::make_shared<TableItem>();
        table->sourceId = 14;
        table->rect = QRectF(300, 100, 200, 80);
        slide.items.push_back(table);
        QJsonArray unread;
        unread.append(QJsonObject{{"xml", QStringLiteral("<p:graphicFrame xmlns:p=\"%1\"><p:nvGraphicFramePr><p:cNvPr id=\"8\" name=\"Diagram\"/><p:cNvGraphicFramePr/><p:nvPr/></p:nvGraphicFramePr></p:graphicFrame>").arg(animMainNs())}});
        slide.props[QStringLiteral("unread")] = unread;
        deck::AnimSequence seq;
        seq.add(deck::makeAnim(QStringLiteral("entr.fade"), 14));
        seq.add(deck::makeAnim(QStringLiteral("entr.wipe"), 8));
        seq.add(deck::makeAnim(QStringLiteral("entr.fly"), 10));
        deck::setAnimations(*d, slide, seq);
        QCOMPARE(int(deck::readAnimations(slide).effects.size()), 3);
        // Another edit keeps them.
        seq = deck::readAnimations(slide);
        seq.add(deck::makeAnim(QStringLiteral("emph.spin"), 14));
        deck::setAnimations(*d, slide, seq);
        QCOMPARE(int(deck::readAnimations(slide).effects.size()), 4);
        // A number no frame, table, or other shape has is a shape that is gone.
        deck::AnimSequence gone = deck::readAnimations(slide);
        gone.add(deck::makeAnim(QStringLiteral("entr.fade"), 99));
        deck::setAnimations(*d, slide, gone);
        QCOMPARE(int(deck::readAnimations(slide).effects.size()), 4);
    }

    // A table and a chart read from a file are given the number the file gave their frame, so that an effect on them finds them.
    void importGivesTablesAndChartsTheirFrameNumbers()
    {
        QString err;
        auto d = deck::importPresentation(pack(chartPptx()), &err);
        QVERIFY2(d, qPrintable(err));
        const auto *pic = chartPicture(*d, *d->pages[0]);
        QVERIFY(pic);
        QCOMPARE(pic->sourceId, 9);
        const QString table =
            QStringLiteral("<p:graphicFrame><p:nvGraphicFramePr><p:cNvPr id=\"8\" name=\"Grid\"/><p:cNvGraphicFramePr/><p:nvPr/></p:nvGraphicFramePr>"
                           "<p:xfrm><a:off x=\"914400\" y=\"914400\"/><a:ext cx=\"914400\" cy=\"254000\"/></p:xfrm>"
                           "<a:graphic><a:graphicData uri=\"http://schemas.openxmlformats.org/drawingml/2006/table\"><a:tbl><a:tblPr/><a:tblGrid><a:gridCol w=\"914400\"/></a:tblGrid>"
                           "<a:tr h=\"254000\"><a:tc><a:txBody><a:bodyPr/><a:lstStyle/><a:p><a:r><a:rPr lang=\"en-US\"/><a:t>x</a:t></a:r></a:p></a:txBody><a:tcPr/></a:tc></a:tr>"
                           "</a:tbl></a:graphicData></a:graphic></p:graphicFrame>");
        Parts p = samplePptx();
        QString xml = QString::fromUtf8(p.data["/ppt/slides/slide1.xml"].xml);
        xml.replace(unknownFrame(8), table);
        p.data["/ppt/slides/slide1.xml"].xml = xml.toUtf8();
        auto withTable = deck::importPresentation(pack(p), &err);
        QVERIFY2(withTable, qPrintable(err));
        const TableItem *t = nullptr;
        for (const auto &it : withTable->pages[0]->items)
            if (it->type() == ItemType::Table) t = static_cast<const TableItem *>(it.get());
        QVERIFY(t);
        QCOMPARE(t->sourceId, 8);
    }

    // Effects on a chart and on a frame kept as written are saved with the file, and read back from it.
    void animationEditSavesEffectsOnChartsAndFrames()
    {
        QString err;
        auto d = deck::importPresentation(pack(chartPptx()), &err);
        QVERIFY2(d, qPrintable(err));
        Page &slide = *d->pages[0];
        deck::AnimSequence seq;
        seq.add(deck::makeAnim(QStringLiteral("entr.fade"), 9));    // the chart
        seq.add(deck::makeAnim(QStringLiteral("entr.wipe"), 8));    // the frame kept as written
        deck::setAnimations(*d, slide, seq);
        QCOMPARE(int(deck::readAnimations(slide).effects.size()), 2);
        const QByteArray bytes = deck::exportPresentation(*d, &err);
        QVERIFY2(!bytes.isEmpty(), qPrintable(err));
        auto back = deck::importPresentation(bytes, &err);
        QVERIFY2(back, qPrintable(err));
        const deck::AnimSequence read = deck::readAnimations(*back->pages[0]);
        QCOMPARE(int(read.effects.size()), 2);
        QVERIFY(!read.effects[0].custom() && !read.effects[1].custom());
    }

    // What an effect does to its shape afterwards takes no part in the effect's own time: hide after a fade that plays three times is
    // at the end of the third, and a spin that goes back when it ends still hides its shape.
    void animationEditHidesAfterTheEffectEnds()
    {
        auto d = editDeck(2);
        Page &slide = *d->pages[0];
        deck::AnimSequence seq;
        deck::Anim fade = deck::makeAnim(QStringLiteral("entr.fade"), 10);
        fade.repeat = 3;
        fade.after = deck::AfterEffect::Hide;
        seq.add(fade);
        deck::setAnimations(*d, slide, seq);
        deck::Timeline tl = deck::playableTimeline(slide);
        const deck::Geometry g = deck::geometryOf(*d, slide);
        auto visible = [&](int done, double ms, int shape) { return deck::statesAt(tl, g, done, ms).value(deck::Target{shape}).visible; };
        QVERIFY(std::abs(tl.steps[0].duration() - 1500) < 5);
        QVERIFY(visible(0, 1400, 10));
        QVERIFY(!visible(0, 1600, 10));
        QVERIFY(!visible(1, -1, 10));
        // A spin that rewinds, and hides.
        deck::AnimSequence spin;
        deck::Anim a = deck::makeAnim(QStringLiteral("emph.spin"), 11);
        a.duration = 1000;
        a.rewind = true;
        a.after = deck::AfterEffect::Hide;
        spin.add(a);
        deck::setAnimations(*d, slide, spin);
        tl = deck::playableTimeline(slide);
        QVERIFY(visible(0, 500, 11));
        QVERIFY(!visible(1, -1, 11));
        QCOMPARE(deck::statesAt(tl, g, 1, -1).value(deck::Target{11}).rotation, 0.0);   // and it is as it was
    }

    // A repeat count a file makes huge does not make a step that long: an effect plays its repeats for at most twenty seconds.
    void animationEditLimitsHugeRepeats()
    {
        auto d = editDeck(1);
        Page &slide = *d->pages[0];
        deck::AnimSequence seq;
        deck::Anim a = deck::makeAnim(QStringLiteral("emph.spin"), 10);
        a.duration = 500;
        a.repeat = 9999;
        seq.add(a);
        deck::setAnimations(*d, slide, seq);
        QCOMPARE(deck::readAnimations(slide).effects[0].repeat, 9999.0);   // the file keeps what it says
        const deck::Timeline tl = deck::playableTimeline(slide);
        QVERIFY2(tl.steps[0].duration() <= 20500, qPrintable(QString::number(tl.steps[0].duration())));
        QVERIFY(tl.steps[0].duration() >= 19000);
        // "Until the end" plays once.
        QString xml = slide.props.value(QStringLiteral("timingXml")).toString();
        xml.replace(QRegularExpression(QStringLiteral("repeatCount=\"\\d+\"")), QStringLiteral("repeatCount=\"indefinite\""));
        slide.props[QStringLiteral("timingXml")] = xml;
        QVERIFY(deck::playableTimeline(slide).steps[0].duration() < 600);
    }

    // A new shape does not take the number of one that was deleted, or of any shape the timing names, in its effects, its kept
    // sequences, or its builds.
    void animationEditNumbersNewShapesPastGoneOnes()
    {
        auto d = editDeck(1);
        Page &slide = *d->pages[0];
        slide.props[QStringLiteral("timingXml")] = animBareTiming(animFadeIn(10, 300) + animFadeIn(20, 300), animXml("<p:bldLst><p:bldP spid='23' grpId='0'/></p:bldLst>"));
        auto fresh = std::make_shared<ShapeItem>();
        fresh->rect = QRectF(400, 100, 80, 40);
        slide.items.push_back(fresh);
        const int number = deck::shapeNumber(slide, fresh->id);
        QVERIFY2(number > 23, qPrintable(QString::number(number)));
    }

    // A shape that is deleted has no effects in the pane, or in the show, and the next change to the slide's animations leaves them
    // out; undoing the deletion brings them back.
    void windowAnimationsFollowDeletedShapes()
    {
        DeckWindow w;
        w.show();
        Editor *ed = w.editor();
        auto page = [ed]() -> Page & { return *ed->doc()->pages[0]; };
        ed->select(page().items[0]->id);
        w.act("anim.set.entr.fade")->trigger();
        ed->select(page().items[1]->id);
        w.act("anim.set.entr.fly")->trigger();
        QCOMPARE(w.animationPane()->rowCount(), 2);
        const QString bodyName = page().items[1]->name;
        ed->select(page().items[1]->id);
        ed->deleteSelection();
        QCOMPARE(w.animationPane()->rowCount(), 1);
        QCOMPARE(int(deck::readAnimations(page(), ed->doc()).effects.size()), 1);
        QCOMPARE(int(deck::playableTimeline(*ed->doc(), page()).steps.size()), 1);   // no click for the shape that is gone
        QCOMPARE(int(deck::playableTimeline(page()).steps.size()), 2);
        ed->undo();
        QCOMPARE(w.animationPane()->rowCount(), 2);
        // Deleted again, a change to the animations takes the stale effect out of the file.
        ed->select(page().items[1]->id);
        ed->deleteSelection();
        ed->select(page().items[0]->id);
        w.act("anim.add.emph.spin")->trigger();
        QCOMPARE(int(deck::readAnimations(page()).effects.size()), 2);
        QCOMPARE(w.animationPane()->rowCount(), 2);
    }

    // The rows picked in the animation pane are effects, not places in the list: when an effect above them goes, the same effects stay picked, and
    // a pick is not carried over to another slide's list.
    void windowAnimationPaneKeepsTheSameEffectsPickedWhenRowsMove()
    {
        DeckWindow w;
        w.show();
        Editor *ed = w.editor();
        auto page = [ed]() -> Page & { return *ed->doc()->pages[0]; };
        ed->select(page().items[0]->id);
        w.act("anim.set.entr.fade")->trigger();
        ed->select(page().items[1]->id);
        w.act("anim.set.entr.fly")->trigger();
        ed->select(page().items[0]->id);
        w.act("anim.add.emph.spin")->trigger();
        ed->select(page().items[1]->id);
        w.act("anim.add.emph.spin")->trigger();
        ed->clearSelection();
        auto *pane = w.animationPane();
        QCOMPARE(pane->rowCount(), 4);
        pane->list()->setCurrentRow(2, QItemSelectionModel::ClearAndSelect);
        QCOMPARE(pane->selectedRows(), QVector<int>({2}));
        // The first effect goes (as an undo elsewhere would take it): the third is the second row now, and still the one picked.
        deck::AnimSequence seq = deck::readAnimations(page(), ed->doc());
        const int pickedShape = seq.effects[2].shape, otherShape = seq.effects[3].shape;
        QVERIFY(pickedShape != otherShape);
        seq.effects.removeAt(0);
        deck::setAnimations(*ed->doc(), page(), seq);
        pane->reload();
        QCOMPARE(pane->rowCount(), 3);
        QCOMPARE(pane->selectedRows(), QVector<int>({1}));
        // The commands mean it too: With Previous changes the effect picked, not the one that took its place in the list.
        w.act("anim.start.with")->trigger();
        const deck::AnimSequence after = deck::readAnimations(page(), ed->doc());
        QCOMPARE(int(after.effects.size()), 3);
        QCOMPARE(after.effects[1].shape, pickedShape);
        QVERIFY2(after.effects[1].start == deck::EffectStart::WithPrevious, qPrintable(QStringLiteral("%1 %2 %3").arg(int(after.effects[0].start)).arg(int(after.effects[1].start)).arg(int(after.effects[2].start))));
        QCOMPARE(after.effects[2].shape, otherShape);
        QVERIFY(after.effects[2].start != deck::EffectStart::WithPrevious);
    }

    // ---- triggers in the Animation pane (Nov 23 2026) ----

private:
    // Three boxes, numbered 10, 11, and 12, on the window's first slide, with this timing.
    static void triggerSlide(Editor *ed, const QString &timing, int boxes = 3)
    {
        Page &slide = *ed->doc()->pages[0];
        for (int i = 0; i < boxes; ++i) {
            auto box = std::make_shared<ShapeItem>();
            box->rect = QRectF(40 + 120 * i, 360, 100, 60);
            box->fill = Fill::solid(ColorRef::rgb(QColor(200, 60, 40)));
            box->sourceId = 10 + i;
            box->name = QStringLiteral("Box %1").arg(i + 1);
            slide.items.push_back(box);
        }
        slide.props[QStringLiteral("timingXml")] = timing;
    }

    static QString dq(QString xml) { return xml.replace(QLatin1Char('\''), QLatin1Char('"')); }   // (the helpers write double quotes)
    static QString keptText(const Page &page) { return deck::readAnimations(page).kept.join(QString()); }

    // Answers the box that asks which object starts the effects: picks `name` (or refuses with Cancel when it is empty), and says what the box showed.
    // Looks for the box every 20 ms, for at most 300 looks.
    struct BoxSeen {
        QString label;
        QStringList items;
        QStringList listNames;   // the accessible names of the lists the box shows
        bool seen = false;
    };
    static void answerTriggerBox(const QString &name, BoxSeen *seen)
    {
        auto look = std::make_shared<std::function<void(int)>>();
        *look = [name, seen, look](int left) {
            for (QWidget *top : QApplication::topLevelWidgets()) {
                auto *box = qobject_cast<QInputDialog *>(top);
                if (!box || box->objectName() != QLatin1String("triggerObjectDialog") || !box->isVisible()) continue;
                seen->seen = true;
                seen->label = box->labelText();
                seen->items = box->comboBoxItems();
                for (QListView *list : box->findChildren<QListView *>()) seen->listNames << list->accessibleName();
                if (name.isEmpty()) {
                    box->reject();
                } else {
                    box->setTextValue(name);
                    box->accept();
                }
                return;
            }
            if (left > 0) QTimer::singleShot(20, [look, left] { (*look)(left - 1); });
        };
        QTimer::singleShot(20, [look] { (*look)(300); });
    }

    // Start is changed in the ribbon's box, as a click would.
    static void chooseStart(QComboBox *start, int data)
    {
        start->setCurrentIndex(start->findData(data));
        Q_EMIT start->activated(start->currentIndex());
    }

    static QString timingForSaveText(const Page &page, int *dropped) { return deck::timingForSave(Document(), page, [](int) { return true; }, dropped); }

private Q_SLOTS:
    // The saved bytes of an interactive sequence stay as the file wrote them through every edit of the main sequence that the pane makes (Nov 23: shown, before
    // the pane lists triggers, so that the data a trigger holds is known to be safe).
    // Fails when off: no (a guard: it passed before the change, since a trigger was a kept node).
    void animationTriggersSurviveEveryPaneEdit()
    {
        DeckWindow w;
        w.show();
        Editor *ed = w.editor();
        triggerSlide(ed, animTriggerTiming(animSteps({animFadeIn(10, 500), animFadeIn(11, 400)}), {{12, animFadeIn(12, 300)}}), 4);   // (a fourth box, 13, for the effects added below)
        Page &page = *ed->doc()->pages[0];
        const QString before = keptText(page);
        QVERIFY(before.contains(QStringLiteral("interactiveSeq")));
        auto *pane = w.animationPane();
        pane->reload();
        QCOMPARE(pane->rowCount(), 3);
        auto stays = [&](const char *what) { QVERIFY2(keptText(page) == before, qPrintable(QString::fromLatin1(what) + page.props.value(QStringLiteral("timingXml")).toString().right(1300))); };
        pane->list()->setCurrentRow(0, QItemSelectionModel::ClearAndSelect);
        w.act("anim.set.emph.spin")->trigger();
        stays("kind");
        w.act("anim.start.with")->trigger();
        stays("start");
        Q_EMIT pane->reorderRequested(1);
        stays("reorder");
        Q_EMIT pane->moveRequested(1, 0);
        stays("move");
        pane->list()->setCurrentRow(0, QItemSelectionModel::ClearAndSelect);
        w.act("anim.remove")->trigger();
        stays("remove");
        QCOMPARE(deck::readAnimations(page).effects.size(), 1);
        ed->select(page.items.back()->id);
        w.act("anim.add.entr.fly")->trigger();
        stays("add");
        w.act("anim.none")->trigger();
        stays("none");
        // On save, too: the timing the file gets still holds the sequence.
        int dropped = 0;
        QVERIFY(timingForSaveText(page, &dropped).contains(QStringLiteral("interactiveSeq")));
    }

    // A trigger is a group in the sequence the pane lists: rows after the main sequence's, one group for each object, in file order.
    // Fails when off: yes (the groups are not read without the change).
    void animationReadsTriggersAsGroups()
    {
        auto d = editDeck(3);
        Page &slide = *d->pages[0];
        slide.props[QStringLiteral("timingXml")] = animTriggerTiming(animSteps({animFadeIn(10, 500)}), {{12, animFadeIn(10, 300)}, {11, animFlyIn(12, 400)}});
        const deck::AnimSequence seq = deck::readAnimations(slide, d.get());
        QVERIFY(seq.editable);
        QCOMPARE(seq.effects.size(), 1);
        QCOMPARE(seq.triggers.size(), 2);
        QCOMPARE(seq.triggers[0].shape, 12);
        QCOMPARE(seq.triggers[1].shape, 11);
        QCOMPARE(seq.rowCount(), 3);
        QCOMPARE(seq.place(1).trigger, 0);
        QCOMPARE(seq.place(2).trigger, 1);
        QCOMPARE(seq.rowOf(1, 0), 2);
        QCOMPARE(seq.anim(2).kind, QStringLiteral("entr.fly"));
        QCOMPARE(seq.anim(2).shape, 12);
        QVERIFY(!seq.triggers[0].locked && !seq.triggers[0].edited());
        const QStringList keys = deck::effectKeys(seq);
        QCOMPARE(keys.size(), 3);
        QCOMPARE(QSet<QString>(keys.cbegin(), keys.cend()).size(), 3);
        // Two sequences of one object are one group, in file order.
        slide.props[QStringLiteral("timingXml")] = animTriggerTiming(animSteps({}), {{12, animFadeIn(10, 300)}, {11, animFadeIn(11, 300)}, {12, animFlyIn(12, 400)}});
        const deck::AnimSequence merged = deck::readAnimations(slide, d.get());
        QCOMPARE(merged.triggers.size(), 2);
        QCOMPARE(merged.triggers[0].effects.size(), 2);
        QCOMPARE(merged.triggers[0].kept.size(), 2);
        QCOMPARE(merged.anim(0).kind, QStringLiteral("entr.fade"));
        QCOMPARE(merged.anim(1).kind, QStringLiteral("entr.fly"));
    }

    // What the model does not hold of a trigger's timing is kept when the trigger is untouched: an edit of a different effect leaves the trigger's saved text
    // as it was (byte for byte), also when the file writes it in its own way; and a trigger that is changed is written afresh and read back the same.
    // Fails when off: yes (with the group always rewritten, the odd text below is lost).
    void animationEditKeepsTriggersNotTouched()
    {
        auto d = editDeck(3);
        Page &slide = *d->pages[0];
        // The second trigger has an attribute and an extension that the model has no field for.
        QString odd = animTriggerTiming(animSteps({animFadeIn(10, 500), animFlyIn(11, 400)}), {{12, animFadeIn(10, 300)}, {11, animFadeIn(12, 400)}});
        QVERIFY(odd.contains(QStringLiteral("evtFilter='cancelBubble'")) || odd.contains(QStringLiteral("evtFilter=\"cancelBubble\"")));
        odd.replace(QStringLiteral("nodeType=\"interactiveSeq\""), QStringLiteral("nodeType=\"interactiveSeq\" bwMode=\"auto\""));
        slide.props[QStringLiteral("timingXml")] = odd;
        deck::AnimSequence seq = deck::readAnimations(slide, d.get());
        const QString keptBefore = seq.kept.join(QString());
        QVERIFY(keptBefore.contains(QStringLiteral("bwMode")));
        // A different effect: the second of the main sequence.
        seq.effects[1].duration = 900;
        deck::setAnimations(*d, slide, seq);
        const deck::AnimSequence after = deck::readAnimations(slide, d.get());
        QCOMPARE(after.effects[1].duration, 900);
        QCOMPARE(after.kept.join(QString()), keptBefore);
        QVERIFY(slide.props.value(QStringLiteral("timingXml")).toString().contains(keptBefore.left(keptBefore.indexOf(QStringLiteral("</p:seq>")))));
        // One of the group's own effects: that group is written afresh (the other stays as it was) and means the same.
        deck::AnimSequence changed = after;
        changed.triggers[1].effects[0].duration = 1500;
        deck::setAnimations(*d, slide, changed);
        const QString xml = slide.props.value(QStringLiteral("timingXml")).toString();
        QVERIFY2(animIdProblem(xml).isEmpty(), qPrintable(animIdProblem(xml)));
        const deck::AnimSequence again = deck::readAnimations(slide, d.get());
        QCOMPARE(again.triggers.size(), 2);
        QCOMPARE(again.triggers[0].shape, 12);
        QCOMPARE(again.triggers[1].shape, 11);
        QCOMPARE(again.triggers[1].effects[0].duration, 1500);
        QCOMPARE(again.kept.size(), 2);
        QCOMPARE(again.kept[0], after.kept[0]);   // the untouched trigger, byte for byte
        const deck::Timeline tl = deck::readTimeline(xml);
        QCOMPARE(tl.triggers.size(), 2);
        QCOMPARE(tl.triggers[1].shape, 11);
        QVERIFY(tl.triggers[1].effects[0].behaviors.size() > 0);
    }

    // A trigger the pane rewrites keeps the sequence the file had around its effects, whatever it holds (Nov 23): a start delay, the end condition, the
    // restart and length of the sequence, a condition for going back. A trigger that starts on the pointer is listed as that, and kept as written.
    // Fails when off: yes (the wrapper was written as a standard one, and the hover group was clicked on).
    void animationTriggerWrapperSurvivesAnEdit()
    {
        const QStringList variants = {QStringLiteral("delay"), QStringLiteral("endSync"), QStringLiteral("rtn"), QStringLiteral("restart"), QStringLiteral("prev"), QStringLiteral("hover")};
        for (const QString &variant : variants) {
            auto d = editDeck(3);
            Page &slide = *d->pages[0];
            QString xml = animTriggerTiming(animSteps({animFadeIn(10, 500)}), {{12, animFadeIn(11, 300)}});
            if (variant == QLatin1String("delay")) xml.replace(dq(QStringLiteral("<p:cond evt='onClick' delay='0'><p:tgtEl>")), dq(QStringLiteral("<p:cond evt='onClick' delay='250'><p:tgtEl>")));
            if (variant == QLatin1String("endSync")) xml.replace(dq(QStringLiteral("<p:endSync evt='end' delay='0'>")), dq(QStringLiteral("<p:endSync evt='end' delay='500'>")));
            if (variant == QLatin1String("rtn")) xml.replace(dq(QStringLiteral("<p:rtn val='all'/>")), dq(QStringLiteral("<p:rtn val='first'/>")));
            if (variant == QLatin1String("restart")) xml.replace(QStringLiteral("restart='whenNotActive'"), QStringLiteral("restart='always' dur='2000'"));
            if (variant == QLatin1String("prev")) {
                const qsizetype at = xml.lastIndexOf(QStringLiteral("</p:cTn></p:seq>"));
                QVERIFY(at > 0);
                xml.insert(at + 8, dq(QStringLiteral("<p:prevCondLst><p:cond evt='onPrev' delay='0'><p:tgtEl><p:spTgt spid='12'/></p:tgtEl></p:cond></p:prevCondLst>")));
            }
            if (variant == QLatin1String("hover")) xml.replace(dq(QStringLiteral("<p:cond evt='onClick' delay='0'><p:tgtEl>")), dq(QStringLiteral("<p:cond evt='onMouseOver' delay='0'><p:tgtEl>")));
            slide.props[QStringLiteral("timingXml")] = xml;
            deck::AnimSequence seq = deck::readAnimations(slide, d.get());
            QVERIFY2(seq.triggers.size() == 1 && seq.triggers[0].effects.size() == 1, qPrintable(variant));
            QCOMPARE(seq.triggers[0].locked, variant == QLatin1String("hover"));
            const QString head = seq.triggers[0].head, tail = seq.triggers[0].tail;
            const QString kept = seq.kept.join(QString());
            seq.triggers[0].effects[0].duration = 1500;
            deck::setAnimations(*d, slide, seq);
            const QString out = slide.props.value(QStringLiteral("timingXml")).toString();
            QVERIFY2(animIdProblem(out).isEmpty(), qPrintable(variant + QLatin1Char(' ') + animIdProblem(out)));
            const deck::AnimSequence after = deck::readAnimations(slide, d.get());
            QVERIFY2(after.triggers.size() == 1, qPrintable(variant));
            if (variant == QLatin1String("hover")) {
                // (not changed here: written as the file had it)
                QCOMPARE(after.kept.join(QString()), kept);
                QVERIFY(after.triggers[0].locked);
                QCOMPARE(after.triggers[0].effects[0].duration, 300);
            } else {
                QCOMPARE(after.triggers[0].effects[0].duration, 1500);
                QVERIFY2(after.triggers[0].head == head, qPrintable(variant));
                QVERIFY2(after.triggers[0].tail == tail, qPrintable(variant));
                QVERIFY2(!after.triggers[0].head.isEmpty(), qPrintable(variant));
            }
        }
    }

    // Two sequences of one object that say different things around their effects can't be one group: listed, locked, and kept as written.
    // Fails when off: yes (they were written as one, with the first one's wrapper).
    void animationTriggerSequencesThatDifferStayLocked()
    {
        auto d = editDeck(3);
        Page &slide = *d->pages[0];
        QString xml = animTriggerTiming(animSteps({animFadeIn(10, 500)}), {{12, animFadeIn(11, 300)}, {12, animFadeIn(10, 300)}});
        const qsizetype second = xml.lastIndexOf(dq(QStringLiteral("<p:endSync evt='end' delay='0'>")));
        QVERIFY(second > 0);
        xml.replace(second, 31, dq(QStringLiteral("<p:endSync evt='end' delay='500'>")));
        slide.props[QStringLiteral("timingXml")] = xml;
        deck::AnimSequence seq = deck::readAnimations(slide, d.get());
        QCOMPARE(seq.triggers.size(), 1);
        QCOMPARE(seq.triggers[0].effects.size(), 2);
        QVERIFY(seq.triggers[0].locked);
        const QString kept = seq.kept.join(QString());
        seq.triggers[0].effects[0].duration = 1500;
        deck::setAnimations(*d, slide, seq);
        QCOMPARE(deck::readAnimations(slide, d.get()).kept.join(QString()), kept);
    }

    // Moving effects between the main sequence and triggers, between triggers, inside one, and out; a trigger left with nothing goes. Written and read back.
    // Fails when off: yes (the model has no groups to move between).
    void animationMovesEffectsBetweenSequences()
    {
        auto d = editDeck(4);
        Page &slide = *d->pages[0];
        deck::AnimSequence seq;
        for (int s : {10, 11, 12}) seq.add(deck::makeAnim(QStringLiteral("entr.fade"), s));
        deck::TriggerRefusal why = deck::TriggerRefusal::TooManyEffects;
        // The first becomes one that waits for a click on box 4 (shape 13); a group is made.
        int row = seq.moveToTrigger(0, 13, &why);
        QCOMPARE(why, deck::TriggerRefusal::None);
        QCOMPARE(seq.effects.size(), 2);
        QCOMPARE(seq.triggers.size(), 1);
        QCOMPARE(row, 2);
        QCOMPARE(seq.anim(row).shape, 10);
        // The second joins it, after the first; the last goes to a group of its own.
        row = seq.moveToTrigger(0, 13);
        QCOMPARE(row, 2);
        QCOMPARE(seq.triggers[0].effects.size(), 2);
        QCOMPARE(seq.triggers[0].effects[1].shape, 11);
        QCOMPARE(seq.effects.size(), 1);
        seq.moveToTrigger(0, 10);
        QCOMPARE(seq.effects.size(), 0);
        QCOMPARE(seq.triggers.size(), 2);
        QCOMPARE(seq.rowCount(), 3);
        // Reorder inside group 0 (rows 0 and 1), then between groups (row 2 takes the place of row 0).
        QCOMPARE(seq.moveRow(1, 0), 0);
        QCOMPARE(seq.anim(0).shape, 11);
        QCOMPARE(seq.moveRow(2, 0), 0);
        QCOMPARE(seq.triggers[0].effects.size(), 3);
        QCOMPARE(seq.triggers[1].effects.size(), 0);
        QCOMPARE(seq.anim(0).shape, 12);
        // Back to the main sequence, at its start.
        QCOMPARE(seq.moveRow(0, 0), 0);
        row = seq.moveToMain(2, 0);
        QCOMPARE(row, 0);
        QCOMPARE(seq.effects.size(), 1);
        QCOMPARE(seq.anim(0).shape, 10);
        // Writes and reads back: the main sequence has one effect, box 4's trigger has two, in order.
        deck::setAnimations(*d, slide, seq);
        const deck::Timeline tl = deck::readTimeline(slide.props.value(QStringLiteral("timingXml")).toString());
        QCOMPARE(tl.steps.size(), 1);
        QCOMPARE(tl.triggers.size(), 1);
        QCOMPARE(tl.triggers[0].shape, 13);
        QCOMPARE(tl.triggers[0].effects.size(), 2);
        // An effect taken out of its trigger leaves the group; the last one takes the group with it, and nothing of it is written.
        seq = deck::readAnimations(slide, d.get());
        seq.removeRow(1);
        seq.removeRow(1);
        QCOMPARE(seq.rowCount(), 1);
        deck::setAnimations(*d, slide, seq);
        QVERIFY(!slide.props.value(QStringLiteral("timingXml")).toString().contains(QStringLiteral("interactiveSeq")));
        // A trigger given up releases its effects to the end of the main sequence, the first starting on a click.
        seq = deck::AnimSequence();
        seq.add(deck::makeAnim(QStringLiteral("entr.fade"), 10));
        seq.moveToTrigger(0, 11);
        seq.add(deck::makeAnim(QStringLiteral("entr.fade"), 12));
        seq.triggers[0].effects[0].start = deck::EffectStart::AfterPrevious;
        seq.releaseTrigger(0);
        QCOMPARE(seq.effects.size(), 2);
        QCOMPARE(seq.effects[1].shape, 10);
        QCOMPARE(seq.effects[1].start, deck::EffectStart::OnClick);
        QCOMPARE(seq.rowCount(), 2);
    }

    // The limits the show plays by hold when effects are put in triggers: 64 objects, 200 effects an object, 1,000 effects a slide. Each refusal changes nothing.
    // Fails when off: yes (no limit, so the 65th object is made).
    void animationTriggerLimitsRefuse()
    {
        deck::AnimSequence seq;
        for (int i = 0; i < 70; ++i) seq.add(deck::makeAnim(QStringLiteral("entr.fade"), 100 + i));
        deck::TriggerRefusal why = deck::TriggerRefusal::None;
        int made = 0;
        for (int i = 0; i < 70; ++i) {
            seq.moveToTrigger(0, 1000 + i, &why);
            if (why != deck::TriggerRefusal::None) break;
            ++made;
        }
        QCOMPARE(made, deck::kMaxTriggers);
        QCOMPARE(why, deck::TriggerRefusal::TooManyTriggers);
        QCOMPARE(seq.triggers.size(), deck::kMaxTriggers);
        QCOMPARE(seq.effects.size(), 70 - deck::kMaxTriggers);
        // An object already waited for takes one more without a new trigger, to its 200.
        deck::AnimSequence big;
        for (int i = 0; i < deck::kMaxTriggerEffects + 3; ++i) big.add(deck::makeAnim(QStringLiteral("entr.fade"), 100 + i));
        int put = 0;
        for (int i = 0; i < deck::kMaxTriggerEffects + 3; ++i) {
            big.moveToTrigger(0, 5, &why);
            if (why != deck::TriggerRefusal::None) break;
            ++put;
        }
        QCOMPARE(put, deck::kMaxTriggerEffects);
        QCOMPARE(why, deck::TriggerRefusal::TooManyEffects);
        QCOMPARE(big.triggers[0].effects.size(), deck::kMaxTriggerEffects);
        QCOMPARE(big.effects.size(), 3);
        // The slide's 1,000 in all: five full objects, and a sixth is refused for the slide.
        deck::AnimSequence all;
        for (int i = 0; i < deck::kMaxSlideTriggerEffects + 5; ++i) all.add(deck::makeAnim(QStringLiteral("entr.fade"), 100 + i));
        int total = 0;
        for (int i = 0; i < deck::kMaxSlideTriggerEffects + 5; ++i) {
            all.moveToTrigger(0, 5000 + i / deck::kMaxTriggerEffects, &why);
            if (why != deck::TriggerRefusal::None) break;
            ++total;
        }
        QCOMPARE(total, deck::kMaxSlideTriggerEffects);
        QCOMPARE(why, deck::TriggerRefusal::TooManyOnSlide);
        QCOMPARE(all.triggerEffects(), deck::kMaxSlideTriggerEffects);
        QCOMPARE(all.effects.size(), 5);
        // A full object takes no effect from another, and the refusal changes nothing; inside its own group an effect moves freely.
        const int rows = all.rowCount();
        const deck::Anim first = all.anim(all.rowOf(0, 0));
        QCOMPARE(all.moveRow(all.rowOf(1, 0), all.rowOf(0, 0), &why), all.rowOf(1, 0));
        QCOMPARE(why, deck::TriggerRefusal::TooManyEffects);
        QCOMPARE(all.rowCount(), rows);
        QCOMPARE(all.anim(all.rowOf(0, 0)).shape, first.shape);
        QCOMPARE(all.moveRow(all.rowOf(0, 0), all.rowOf(0, 5), &why), all.rowOf(0, 5));
        QCOMPARE(why, deck::TriggerRefusal::None);
    }

    // A file's trigger that holds more than the model reads (hundreds of nodes, many objects) is read to a bound, counted, and is not edited.
    // Fails when off: yes (unbounded, the reads count 4,000).
    void animationHostileTriggersAreReadToABound()
    {
        auto d = editDeck(1);
        Page &slide = *d->pages[0];
        QVector<QPair<int, QString>> list;
        QString many;
        for (int i = 0; i < 1500; ++i) many += animFadeIn(10, 100);
        for (int i = 0; i < 4; ++i) list.push_back({10 + i, many});
        slide.props[QStringLiteral("timingXml")] = animTriggerTiming(animSteps({}), list);
        const qint64 reads = deck::animationEffectsReadForTest();
        const deck::AnimSequence seq = deck::readAnimations(slide, d.get());
        QVERIFY(!seq.editable);
        QVERIFY(deck::animationEffectsReadForTest() - reads <= 2000);
        QVERIFY(deck::animationEffectsReadForTest() - reads >= 1500);
        QVERIFY(seq.triggerEffects() <= 2000);
    }

    // The pane lists the main sequence, then a title for each trigger ("When Box 2 is clicked") over its effects, in file order; the rows picked are effects, never titles.
    // Fails when off: yes (no titles, and no rows after the main sequence's).
    void windowPaneListsTriggerGroups()
    {
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        Editor *ed = w.editor();
        triggerSlide(ed, animTriggerTiming(animSteps({animFadeIn(10, 500)}), {{12, animFadeIn(10, 300)}, {11, animFlyIn(12, 400)}}));
        auto *pane = w.animationPane();
        pane->reload();
        QCOMPARE(pane->rowCount(), 3);
        QListWidget *list = pane->list();
        QCOMPARE(list->count(), 5);   // one main effect, two titles, two effects
        QCOMPARE(list->item(0)->text().left(2), QStringLiteral("1."));
        QCOMPARE(list->item(1)->text(), QStringLiteral("When Box 3 is clicked"));
        QCOMPARE(list->item(3)->text(), QStringLiteral("When Box 2 is clicked"));
        QVERIFY(!(list->item(1)->flags() & Qt::ItemIsSelectable));
        QVERIFY(list->item(2)->text().contains(QStringLiteral("Box 1")));
        list->setCurrentRow(4, QItemSelectionModel::ClearAndSelect);
        QCOMPARE(pane->selectedRows(), QVector<int>({2}));
        QCOMPARE(int(ed->selection().size()), 1);   // the effect's own shape (Box 3) is selected on the slide
        QCOMPARE(pane->effect(2)->shape, 12);
        // A click on a title picks nothing.
        list->setCurrentRow(1, QItemSelectionModel::ClearAndSelect);
        QVERIFY(pane->selectedRows().isEmpty());
        // Preview is for the rows of the slide as it plays: Play All is of the main sequence.
        QVERIFY(w.act("anim.preview")->isEnabled());
    }

    // The Start box: "When an Object Is Clicked" asks which object (all the objects of the slide by name, not the effect's own target when the effect makes it appear,
    // and it says why in the box), makes the trigger as ONE undo step, and undo gives back the saved timing byte for byte.
    // Fails when off: yes (no such choice).
    void windowStartWhenAnObjectIsClicked()
    {
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        Editor *ed = w.editor();
        triggerSlide(ed, animTiming(animSteps({animFadeIn(10, 500), animFlyIn(11, 400)})));
        auto pageRef = [ed]() -> Page & { return *ed->doc()->pages[0]; };  // (an undo gives the document new pages)
        const QString saved = pageRef().props.value(QStringLiteral("timingXml")).toString();
        auto *start = w.ribbon()->findChild<QComboBox *>(QStringLiteral("animStartBox"));
        QVERIFY(start);
        QVERIFY(start->findData(3) >= 0);
        auto *pane = w.animationPane();
        pane->reload();
        pane->list()->setCurrentRow(0, QItemSelectionModel::ClearAndSelect);   // Box 1's entrance
        const int undoDepth = ed->undoStack()->index();
        BoxSeen seen;
        answerTriggerBox(QStringLiteral("Box 3"), &seen);
        chooseStart(start, 3);
        QVERIFY(seen.seen);
        // Box 1 is not listed: the effect brings it in, so it can't be clicked to start the effect.
        QVERIFY(!seen.items.contains(QStringLiteral("Box 1")));
        QVERIFY(seen.items.contains(QStringLiteral("Box 2")) && seen.items.contains(QStringLiteral("Box 3")));
        QVERIFY2(seen.label.contains(QStringLiteral("can't be clicked before it appears")), qPrintable(seen.label));
        deck::AnimSequence seq = deck::readAnimations(pageRef(), ed->doc());
        QCOMPARE(seq.effects.size(), 1);
        QCOMPARE(seq.triggers.size(), 1);
        QCOMPARE(seq.triggers[0].shape, 12);
        QCOMPARE(seq.triggers[0].effects[0].shape, 10);
        QCOMPARE(ed->undoStack()->index(), undoDepth + 1);
        QCOMPARE(pane->list()->item(1)->text(), QStringLiteral("When Box 3 is clicked"));
        ed->undo();
        QCOMPARE(pageRef().props.value(QStringLiteral("timingXml")).toString(), saved);
        QCOMPARE(deck::readAnimations(pageRef(), ed->doc()).triggers.size(), 0);
        ed->redo();
        QCOMPARE(deck::readAnimations(pageRef(), ed->doc()).triggers.size(), 1);
        // Cancel changes nothing, and the box goes back to what the effect has.
        const QString now = pageRef().props.value(QStringLiteral("timingXml")).toString();
        const int depth = ed->undoStack()->index();
        pane->list()->clearSelection();
        pane->list()->setCurrentRow(2, QItemSelectionModel::ClearAndSelect);   // the effect in the trigger (rows: main, title, effect)
        QCOMPARE(pane->selectedRows(), QVector<int>({1}));
        QCOMPARE(start->currentData().toInt(), 3);
        BoxSeen cancelled;
        answerTriggerBox(QString(), &cancelled);
        chooseStart(start, 3);
        QVERIFY(cancelled.seen);
        QCOMPARE(pageRef().props.value(QStringLiteral("timingXml")).toString(), now);
        QCOMPARE(ed->undoStack()->index(), depth);
        QCOMPARE(start->currentData().toInt(), 3);
        // A choice of the slide's own starts moves the effect back to the end of the main sequence: one step, and it undoes.
        chooseStart(start, int(deck::EffectStart::AfterPrevious));
        seq = deck::readAnimations(pageRef(), ed->doc());
        QCOMPARE(seq.triggers.isEmpty() || seq.triggers[0].effects.isEmpty(), true);
        QCOMPARE(seq.effects.size(), 2);
        QCOMPARE(seq.effects[1].shape, 10);
        QCOMPARE(seq.effects[1].start, deck::EffectStart::AfterPrevious);
        QCOMPARE(ed->undoStack()->index(), depth + 1);
        ed->undo();
        QCOMPARE(pageRef().props.value(QStringLiteral("timingXml")).toString(), now);
    }

    // The pane edits the groups: a drag of a main effect onto a trigger's effect moves it there; the arrows reorder inside a group and stop at its ends; Delete removes
    // an effect of a trigger (the last one takes the title with it); each is ONE step and undoes to the saved bytes.
    // Fails when off: yes (rows of triggers can't be moved or removed).
    void windowPaneMovesAndRemovesInGroups()
    {
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        Editor *ed = w.editor();
        QString two = animTriggerTiming(animSteps({animFadeIn(10, 500)}), {{12, animFadeIn(10, 300)}});
        triggerSlide(ed, two);
        auto pageRef = [ed]() -> Page & { return *ed->doc()->pages[0]; };  // (an undo gives the document new pages)
        auto *pane = w.animationPane();
        pane->reload();
        QCOMPARE(pane->rowCount(), 2);
        const QString saved = pageRef().props.value(QStringLiteral("timingXml")).toString();
        int depth = ed->undoStack()->index();
        // Drop the main effect on the trigger's effect: it joins the group, in its place.
        Q_EMIT pane->moveRequested(0, 1);
        deck::AnimSequence seq = deck::readAnimations(pageRef(), ed->doc());
        QCOMPARE(seq.effects.size(), 0);
        QCOMPARE(seq.triggers[0].effects.size(), 2);
        QCOMPARE(seq.triggers[0].effects[0].duration, 500);
        QCOMPARE(ed->undoStack()->index(), depth + 1);
        QCOMPARE(pane->selectedRows(), QVector<int>({0}));
        // Re-order: later, then it can go no further.
        Q_EMIT pane->reorderRequested(1);
        QCOMPARE(deck::readAnimations(pageRef(), ed->doc()).triggers[0].effects[1].duration, 500);
        QCOMPARE(ed->undoStack()->index(), depth + 2);
        Q_EMIT pane->reorderRequested(1);
        QCOMPARE(deck::readAnimations(pageRef(), ed->doc()).triggers[0].effects[1].duration, 500);
        // Delete the picked effect of the trigger.
        Q_EMIT pane->removeRequested({1});
        seq = deck::readAnimations(pageRef(), ed->doc());
        QCOMPARE(seq.triggers[0].effects.size(), 1);
        Q_EMIT pane->removeRequested({0});
        seq = deck::readAnimations(pageRef(), ed->doc());
        QCOMPARE(seq.rowCount(), 0);
        QVERIFY(!pageRef().props.contains(QStringLiteral("timingXml")));
        QCOMPARE(pane->list()->count(), 0);
        while (ed->undoStack()->index() > depth) ed->undo();
        QCOMPARE(pageRef().props.value(QStringLiteral("timingXml")).toString(), saved);
    }

    // Deleting or cutting the object that effects wait for: its effects go to the end of the main sequence (the first on a click), the status bar says so, it is the
    // same undo step as the delete, and nothing is left waiting for nothing.
    // Fails when off: yes (the effects stay in a trigger of a shape that is gone).
    void windowDeletingTheTriggerObjectReleasesItsEffects()
    {
        for (const bool cut : {false, true}) {
            DeckWindow w;
            w.show();
            Editor *ed = w.editor();
            triggerSlide(ed, animTriggerTiming(animSteps({animFadeIn(10, 500)}), {{12, animFadeIn(11, 300)}, {12, animFlyIn(10, 200)}}));
            auto pageRef = [ed]() -> Page & { return *ed->doc()->pages[0]; };  // (an undo gives the document new pages)
            const QString saved = pageRef().props.value(QStringLiteral("timingXml")).toString();
            const int items = int(pageRef().items.size());
            const int depth = ed->undoStack()->index();
            ed->select(pageRef().items.back()->id);   // Box 3 (12)
            if (cut) ed->cut();
            else ed->deleteSelection();
            QCOMPARE(int(pageRef().items.size()), items - 1);
            QCOMPARE(ed->undoStack()->index(), depth + 1);
            const deck::AnimSequence seq = deck::readAnimations(pageRef(), ed->doc());
            QCOMPARE(seq.triggers.size() ? seq.triggers[0].effects.size() : 0, 0);
            QCOMPARE(seq.effects.size(), 3);
            QCOMPARE(seq.effects[1].shape, 11);
            QCOMPARE(seq.effects[1].start, deck::EffectStart::OnClick);
            QCOMPARE(seq.effects[2].shape, 10);
            QVERIFY(deck::readTimeline(pageRef().props.value(QStringLiteral("timingXml")).toString()).triggers.isEmpty());
            QVERIFY2(w.statusBar()->currentMessage().contains(QStringLiteral("main sequence")), qPrintable(w.statusBar()->currentMessage()));
            ed->undo();
            QCOMPARE(int(pageRef().items.size()), items);
            QCOMPARE(pageRef().props.value(QStringLiteral("timingXml")).toString(), saved);
        }
    }

    // The pane names a group that starts on the pointer truthfully; the object box walks the slide once, however many objects it holds, and its list has a name.
    // Fails when off: yes (the title said "clicked"; the box walked the slide once for each object).
    void windowTriggerBoxNamesAndWalksOnce()
    {
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        Editor *ed = w.editor();
        QString hover = animTriggerTiming(animSteps({animFadeIn(10, 500)}), {{12, animFadeIn(11, 300)}});
        hover.replace(dq(QStringLiteral("<p:cond evt='onClick' delay='0'><p:tgtEl>")), dq(QStringLiteral("<p:cond evt='onMouseOver' delay='0'><p:tgtEl>")));
        triggerSlide(ed, hover);
        auto *pane = w.animationPane();
        pane->reload();
        QCOMPARE(pane->list()->item(1)->text(), QStringLiteral("When the pointer is over Box 3"));
        // Many objects: the type of each is asked a counted number of times.
        struct CountedShape : ShapeItem {
            int *calls = nullptr;
            ItemType type() const override
            {
                ++*calls;
                return ShapeItem::type();
            }
        };
        int calls = 0;
        const int many = 300;
        Page &slide = *ed->doc()->pages[0];
        for (int i = 0; i < many; ++i) {
            auto box = std::make_shared<CountedShape>();
            box->calls = &calls;
            box->rect = QRectF(10 + (i % 20) * 40, 100 + (i / 20) * 20, 30, 15);
            box->sourceId = 100 + i;
            slide.items.push_back(box);
        }
        slide.props[QStringLiteral("timingXml")] = animTriggerTiming(animSteps({animFadeIn(10, 500)}), {{101, animFlyIn(11, 300)}});
        pane->reload();
        Q_EMIT ed->changed();   // (the window reads the slide's sequence, as it does after any change)
        pane->list()->setCurrentRow(2, QItemSelectionModel::ClearAndSelect);
        auto *start = w.ribbon()->findChild<QComboBox *>(QStringLiteral("animStartBox"));
        QVERIFY(start);
        BoxSeen seen;
        answerTriggerBox(QString(), &seen);
        calls = 0;
        chooseStart(start, 3);
        QVERIFY(seen.seen);
        QVERIFY2(calls < 100 * many, qPrintable(QString::number(calls)));   // (about 50 for each with one walk, about 350 with one walk for each object)
        QVERIFY(seen.items.size() > many);
        QVERIFY2(!seen.listNames.isEmpty() && !seen.listNames[0].isEmpty(), qPrintable(seen.listNames.join(QLatin1Char('|'))));
    }

    // An effect kind chosen for the effect of a group that can't be changed here is refused, and adds nothing.
    // Fails when off: yes (the kind was applied to a copy that is not written, with a step made).
    void windowKindForALockedTriggerIsRefused()
    {
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        Editor *ed = w.editor();
        QString hover = animTriggerTiming(animSteps({animFadeIn(10, 500)}), {{12, animFadeIn(11, 300)}});
        hover.replace(dq(QStringLiteral("<p:cond evt='onClick' delay='0'><p:tgtEl>")), dq(QStringLiteral("<p:cond evt='onMouseOver' delay='0'><p:tgtEl>")));
        triggerSlide(ed, hover);
        auto pageRef = [ed]() -> Page & { return *ed->doc()->pages[0]; };
        const QString saved = pageRef().props.value(QStringLiteral("timingXml")).toString();
        auto *pane = w.animationPane();
        pane->reload();
        Q_EMIT ed->changed();   // (the window reads the slide's sequence, as it does after any change)
        pane->list()->setCurrentRow(2, QItemSelectionModel::ClearAndSelect);   // the effect in the locked group
        QCOMPARE(pane->selectedRows(), QVector<int>({1}));
        const int depth = ed->undoStack()->index();
        w.act(QStringLiteral("anim.set.entr.box"))->trigger();
        QCOMPARE(ed->undoStack()->index(), depth);
        QCOMPARE(pageRef().props.value(QStringLiteral("timingXml")).toString(), saved);
        QVERIFY2(w.statusBar()->currentMessage().contains(QStringLiteral("can't be changed here")), qPrintable(w.statusBar()->currentMessage()));
    }

    // Start, with only an object selected on the slide, changes the effects of the slide's own sequence; the object's trigger effects wait for their rows.
    // Fails when off: yes (the trigger effects moved into the main sequence).
    void windowStartOfASelectedObjectLeavesItsTriggerEffects()
    {
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        Editor *ed = w.editor();
        triggerSlide(ed, animTriggerTiming(animSteps({animFadeIn(11, 500)}), {{12, animFadeIn(10, 300)}}));
        auto pageRef = [ed]() -> Page & { return *ed->doc()->pages[0]; };
        auto *start = w.ribbon()->findChild<QComboBox *>(QStringLiteral("animStartBox"));
        QVERIFY(start);
        w.animationPane()->reload();
        w.animationPane()->list()->clearSelection();
        for (const ItemPtr &it : pageRef().items)
            if (it->name == QStringLiteral("Box 1")) ed->select(it->id);   // (10): its effect waits for a click on Box 3
        chooseStart(start, int(deck::EffectStart::AfterPrevious));
        const deck::AnimSequence seq = deck::readAnimations(pageRef(), ed->doc());
        QCOMPARE(seq.effects.size(), 1);
        QCOMPARE(seq.triggers.size(), 1);
        QCOMPARE(seq.triggers[0].effects.size(), 1);
    }

    // Two objects can share a number after a paste; deleting one does not let go of the group while the other is there, and deleting the last does.
    // Fails when off: yes (the group was released with the first).
    void windowDeletingOneOfTwoObjectsWithTheSameNumberKeepsTheTrigger()
    {
        DeckWindow w;
        w.show();
        Editor *ed = w.editor();
        triggerSlide(ed, animTriggerTiming(animSteps({animFadeIn(10, 500)}), {{12, animFadeIn(11, 300)}}));
        auto pageRef = [ed]() -> Page & { return *ed->doc()->pages[0]; };
        auto twin = std::make_shared<ShapeItem>();
        twin->rect = QRectF(500, 360, 100, 60);
        twin->sourceId = 12;
        twin->name = QStringLiteral("Twin");
        pageRef().items.push_back(twin);
        for (const ItemPtr &it : pageRef().items)
            if (it->name == QStringLiteral("Box 3")) ed->select(it->id);   // (12)
        ed->deleteSelection();
        deck::AnimSequence seq = deck::readAnimations(pageRef(), ed->doc());
        QCOMPARE(seq.triggers.size(), 1);
        QCOMPARE(seq.triggers[0].effects.size(), 1);
        QCOMPARE(seq.effects.size(), 1);
        ed->select(pageRef().items.back()->id);   // the twin
        ed->deleteSelection();
        seq = deck::readAnimations(pageRef(), ed->doc());
        QCOMPARE(seq.effects.size(), 2);
    }

    // A slide's copy keeps its triggers on its own objects: the copy's trigger is the copy's object, and the original's is untouched.
    // Fails when off: no (a guard: the slide copy keeps the objects' numbers, so the triggers follow).
    void windowDuplicateSlideKeepsTriggersOnTheCopies()
    {
        DeckWindow w;
        w.show();
        Editor *ed = w.editor();
        triggerSlide(ed, animTriggerTiming(animSteps({animFadeIn(10, 500)}), {{12, animFadeIn(11, 300)}}));
        const QString original = ed->doc()->pages[0]->props.value(QStringLiteral("timingXml")).toString();
        w.duplicateSlide();
        QCOMPARE(int(ed->doc()->pages.size()), 2);
        const Page &copy = *ed->doc()->pages[1];
        const deck::AnimSequence seq = deck::readAnimations(copy, ed->doc());
        QCOMPARE(seq.triggers.size(), 1);
        int found = 0;
        for (const ItemPtr &it : copy.items)
            if (it->sourceId == seq.triggers[0].shape && it->name == QStringLiteral("Box 3")) ++found;
        QCOMPARE(found, 1);
        for (const ItemPtr &it : ed->doc()->pages[0]->items) QVERIFY(!copy.items.empty() && it->id != copy.items.back()->id);
        QCOMPARE(ed->doc()->pages[0]->props.value(QStringLiteral("timingXml")).toString(), original);
        // The copy plays its own trigger: its object is clickable there.
        const deck::Timeline tl = deck::playableTimeline(*ed->doc(), copy);
        QCOMPARE(tl.triggers.size(), 1);
    }

    // A trigger made in the pane is kept by the app's own save and open, in each format the app saves: in .pptx the object clicked is the same object after the file is
    // opened (found by its name) and what it plays is what was made; .odp gets the sequence written, and its open says that animations are left out (as for all animations).
    // Fails when off: yes (with no trigger made, none is found after the open).
    void windowTriggerMadeInThePaneSurvivesSaveAndOpen()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        // (the save in .odp lists what does not come back; this test answers it, so it also passes alone)
        jp::setLossyStandIn([](const jp::LossyAsk &, bool *) { return jp::LossyChoice::SaveAnyway; });
        const auto reset = qScopeGuard([] { jp::setLossyStandIn({}); });
        for (const char *ext : {"pptx", "odp"}) {
            DeckWindow w;
            w.resize(1200, 800);
            w.show();
            Editor *ed = w.editor();
            triggerSlide(ed, animTiming(animSteps({animFadeIn(10, 500)})));
            auto *pane = w.animationPane();
            pane->reload();
            pane->list()->setCurrentRow(0, QItemSelectionModel::ClearAndSelect);
            auto *start = w.ribbon()->findChild<QComboBox *>(QStringLiteral("animStartBox"));
            QVERIFY(start);
            BoxSeen seen;
            answerTriggerBox(QStringLiteral("Box 3"), &seen);
            chooseStart(start, 3);
            QVERIFY(seen.seen);
            QCOMPARE(deck::readAnimations(*ed->doc()->pages[0], ed->doc()).triggers.size(), 1);
            const QString path = dir.filePath(QStringLiteral("made.") + QLatin1String(ext));
            QVERIFY2(w.saveTo(path), ext);
            DeckWindow second;
            QStringList told;
            second.setNotifier([&told](const QString &title, const QString &text) { told << title + QStringLiteral(": ") + text; });
            QVERIFY2(second.openFile(path), ext);
            if (QLatin1String(ext) == QLatin1String("odp")) {
                // The format holds the trigger (written, as a sequence of its own), and opening it reads it back.
                QFile file(path);
                QVERIFY(file.open(QIODevice::ReadOnly));
                QMap<QString, QByteArray> zip;
                QString err;
                QVERIFY2(readZip(file.readAll(), zip, &err), qPrintable(err));
                const QString content = QString::fromUtf8(zip.value(QStringLiteral("content.xml")));
                QCOMPARE(int(content.count(QStringLiteral("presentation:node-type=\"interactive-sequence\""))), 1);
            }
            QVERIFY2(told.isEmpty(), qPrintable(told.join(QLatin1Char('|'))));   // nothing was left out
            const Page &page = *second.editor()->doc()->pages[0];
            const deck::AnimSequence seq = deck::readAnimations(page, second.editor()->doc());
            QVERIFY2(seq.triggers.size() == 1, ext);
            QCOMPARE(seq.triggers[0].effects.size(), 1);
            QString clicked, animated;
            for (const ItemPtr &it : page.items) {
                if (it->sourceId == seq.triggers[0].shape) clicked = it->name;
                if (it->sourceId == seq.triggers[0].effects[0].shape) animated = it->name;
            }
            QCOMPARE(clicked, QStringLiteral("Box 3"));
            QCOMPARE(animated, QStringLiteral("Box 1"));
            QCOMPARE(seq.triggers[0].effects[0].kind, QStringLiteral("entr.fade"));
        }
    }

    // Play From on an effect of a trigger plays that trigger's effects (one step of them), over the slide.
    // Fails when off: yes (Play From plays the main sequence from a step it does not have).
    void windowPreviewPlaysTheTriggerGroup()
    {
        DeckWindow w;
        w.resize(1200, 800);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        triggerSlide(ed, animTriggerTiming(animSteps({animFadeIn(10, 500), animFadeIn(11, 500)}), {{12, animFlyIn(10, 400)}}));
        auto *pane = w.animationPane();
        pane->reload();
        QCOMPARE(pane->rowCount(), 3);
        pane->list()->setCurrentRow(3, QItemSelectionModel::ClearAndSelect);   // main, main, title, the trigger's effect
        QCOMPARE(pane->selectedRows(), QVector<int>({2}));
        Q_EMIT pane->playRequested(2);
        QPointer<AnimationPreview> preview;
        QTRY_VERIFY(preview = w.findChild<AnimationPreview *>(QStringLiteral("animationPreview")));
        QVERIFY(preview->isPlaying());
        QCOMPARE(preview->step(), 0);
        QVERIFY2(preview->length() > 300 && preview->length() < 450, qPrintable(QString::number(preview->length())));   // the trigger's 400 ms, not the main sequence's 1,000
        preview->cancel();
        // An object nothing waits for has nothing to play.
        AnimationPreview other(ed->doc(), &ed->cache(), w.centralWidget());
        QVERIFY(!other.playTrigger(0, QRect(0, 0, 100, 60), 11));
    }

    // The new pictures, when JD_TRIGGER_SHOTS names a folder.
    void triggerPaneScreenshots()
    {
        const QString folder = qEnvironmentVariable("JD_TRIGGER_SHOTS");
        if (folder.isEmpty()) QSKIP("JD_TRIGGER_SHOTS names the folder for the pictures");
        jp::applyUiTheme(1);
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        triggerSlide(ed, animTriggerTiming(animSteps({animFadeIn(10, 500)}), {{12, animFadeIn(11, 300)}, {11, animFlyIn(12, 400)}}));
        w.ribbon()->showTab(w.ribbon()->tab(QStringLiteral("Animations")));
        w.showAnimationPane(true);
        w.animationPane()->reload();
        w.animationPane()->list()->setCurrentRow(2, QItemSelectionModel::ClearAndSelect);
        QTRY_VERIFY(w.animationPane()->isVisible());
        QApplication::processEvents();
        QVERIFY(w.grab().toImage().save(QDir(folder).filePath(QStringLiteral("trigger-pane.png"))));
        BoxSeen seen;
        auto *start = w.ribbon()->findChild<QComboBox *>(QStringLiteral("animStartBox"));
        QVERIFY(start);
        w.animationPane()->list()->setCurrentRow(0, QItemSelectionModel::ClearAndSelect);
        QTimer::singleShot(400, [&w, folder] {
            for (QWidget *top : QApplication::topLevelWidgets())
                if (auto *box = qobject_cast<QInputDialog *>(top); box && box->objectName() == QLatin1String("triggerObjectDialog")) {
                    box->grab().save(QDir(folder).filePath(QStringLiteral("trigger-box.png")));
                    box->reject();
                }
        });
        chooseStart(start, 3);
    }

    // A build of what a kept sequence aims at stays with it.
    void animationEditKeepsBuildsOfKeptSequences()
    {
        auto d = editDeck(2);
        Page &slide = *d->pages[0];
        deck::AnimSequence seq;
        seq.add(deck::makeAnim(QStringLiteral("entr.fade"), 10));
        deck::setAnimations(*d, slide, seq);
        QString xml = slide.props.value(QStringLiteral("timingXml")).toString();
        const QString waits = animXml("<p:seq concurrent='1' nextAc='seek'><p:cTn id='30' restart='whenNotActive' fill='hold' evtFilter='cancelBubble' nodeType='interactiveSeq'><p:stCondLst><p:cond evt='onClick' delay='0'><p:tgtEl><p:spTgt spid='11'/></p:tgtEl></p:cond></p:stCondLst>"
                                      "<p:endSync evt='end' delay='0'><p:rtn val='all'/></p:endSync><p:childTnLst/></p:cTn><p:nextCondLst><p:cond evt='onClick' delay='0'><p:tgtEl><p:spTgt spid='11'/></p:tgtEl></p:cond></p:nextCondLst></p:seq>");
        const QString tail = QStringLiteral("</p:childTnLst></p:cTn></p:par></p:tnLst>");
        QVERIFY(xml.contains(tail));
        xml.replace(tail, waits + tail);
        xml.replace(QStringLiteral("</p:bldLst>"), QStringLiteral("<p:bldP spid=\"11\" grpId=\"0\" animBg=\"1\"/></p:bldLst>"));
        slide.props[QStringLiteral("timingXml")] = xml;
        seq = deck::readAnimations(slide);
        QVERIFY(seq.editable);
        QCOMPARE(int(seq.kept.size()), 1);
        seq.add(deck::makeAnim(QStringLiteral("entr.fly"), 3));
        deck::setAnimations(*d, slide, seq);
        const QString written = slide.props.value(QStringLiteral("timingXml")).toString();
        QVERIFY(written.contains(waits));
        QVERIFY2(written.contains(QStringLiteral("<p:bldP spid=\"11\"")), qPrintable(written.right(500)));
        QVERIFY2(animIdProblem(written).isEmpty(), qPrintable(animIdProblem(written)));
    }

    // A paragraph that is gone has no effect: not in the pane, not written, and not a click in the show.
    void animationEditDropsParagraphsThatAreGone()
    {
        auto d = editDeck();
        Page &slide = *d->pages[0];
        deck::AnimSequence seq;
        seq.add(deck::makeAnim(QStringLiteral("entr.fade"), 3));
        deck::setByParagraph(seq, 0, true, *d, slide);
        deck::setAnimations(*d, slide, seq);
        QCOMPARE(int(deck::playableTimeline(*d, slide).steps.size()), 3);
        QTextDocument *story = d->storyDoc(static_cast<TextItem *>(slide.items[1].get())->storyId);
        story->setPlainText(QStringLiteral("First paragraph\nSecond paragraph"));
        QCOMPARE(int(deck::readAnimations(slide).effects.size()), 3);
        QCOMPARE(int(deck::readAnimations(slide, d.get()).effects.size()), 2);
        QCOMPARE(int(deck::playableTimeline(*d, slide).steps.size()), 2);
        // The next write leaves it out.
        deck::AnimSequence again = deck::readAnimations(slide);
        again.add(deck::makeAnim(QStringLiteral("entr.fly"), 2));
        deck::setAnimations(*d, slide, again);
        QCOMPARE(int(deck::readAnimations(slide).effects.size()), 3);
    }

    // A kept effect nested deeper than a hundred levels is written back whole.
    void animationEditKeepsDeepEffects()
    {
        auto d = editDeck(1);
        Page &slide = *d->pages[0];
        QString inner = animXml("<p:set><p:cBhvr><p:cTn dur='1' fill='hold' id='900'/><p:tgtEl><p:spTgt spid='10'/></p:tgtEl><p:attrNameLst><p:attrName>style.visibility</p:attrName></p:attrNameLst></p:cBhvr><p:to><p:strVal val='visible'/></p:to></p:set>");
        for (int i = 0; i < 40; ++i) inner = animXml("<p:par><p:cTn fill='hold' id='%1'><p:childTnLst>").arg(100 + i) + inner + animXml("</p:childTnLst></p:cTn></p:par>");
        const QString effect = animXml("<p:par><p:cTn presetID='77' presetClass='entr' presetSubtype='0' fill='hold' nodeType='clickEffect' id='5'><p:stCondLst><p:cond delay='0'/></p:stCondLst><p:childTnLst>")
                               + inner + animXml("</p:childTnLst></p:cTn></p:par>");
        slide.props[QStringLiteral("timingXml")] = animBareTiming(effect);
        deck::AnimSequence seq = deck::readAnimations(slide);
        QCOMPARE(int(seq.effects.size()), 1);
        QVERIFY(seq.effects[0].custom());
        seq.add(deck::makeAnim(QStringLiteral("entr.fade"), 3));
        deck::setAnimations(*d, slide, seq);
        const QString xml = slide.props.value(QStringLiteral("timingXml")).toString();
        QCOMPARE(xml.count(QStringLiteral("<p:par>")), effect.count(QStringLiteral("<p:par>")) + 5);   // the nested pars, and each click's two and the new effect's one
        QVERIFY(xml.contains(QStringLiteral("spid=\"10\"")));
        QVERIFY2(animIdProblem(xml).isEmpty(), qPrintable(animIdProblem(xml)));
    }

    // The Repeat box keeps a repeat that is not a whole number.
    void animationOptionsDialogKeepsFractionalRepeats()
    {
        deck::Anim a = deck::makeAnim(QStringLiteral("entr.fade"), 3);
        a.repeat = 2.5;
        AnimationOptionsDialog dlg(a, false, AnimationOptionsDialog::TimingTab);
        QCOMPARE(dlg.result().repeat, 2.5);
        a.repeat = 3;
        AnimationOptionsDialog whole(a, false, AnimationOptionsDialog::TimingTab);
        QCOMPARE(whole.result().repeat, 3.0);
    }

    // The gallery's pictures say what each effect is called, under the picture.
    void animationGalleryPicturesAreNamed()
    {
        const deck::EffectKind &kind = *deck::effectKind(QStringLiteral("entr.fly"));
        const QSize size(64, 60);
        const QImage plain = effectIcon(kind).pixmap(size).toImage(), named = effectIcon(kind, QString(), true).pixmap(size).toImage();
        QVERIFY(plain != named);
        // The name is in the bottom of the picture, and the slide above it.
        int ink = 0;
        for (int y = size.height() - 12; y < size.height(); ++y)
            for (int x = 8; x < size.width() - 8; ++x)
                if (qAlpha(named.pixel(x, y)) > 160) ++ink;
        QVERIFY2(ink > 15, qPrintable(QString::number(ink)));
        QCOMPARE(qAlpha(named.pixel(4, size.height() - 3)), 0);
        QVERIFY(qAlpha(plain.pixel(4, size.height() - 3)) > 0);
    }

    // The windows of the animation feature, as pictures, when JD_ANIM_SHOTS names a folder (the other times it only checks that they draw).
    void animationScreenshots()
    {
        const QString folder = qEnvironmentVariable("JD_ANIM_SHOTS");
        DeckWindow w;
        w.resize(1440, 900);
        w.show();
        QVERIFY(QTest::qWaitForWindowExposed(&w));
        Editor *ed = w.editor();
        w.newSlide(QStringLiteral("obj"));
        auto slidePage = [ed]() -> Page & { return *ed->doc()->pages[ed->currentPage()]; };
        ed->doc()->storyDoc(static_cast<TextItem *>(slidePage().items[0].get())->storyId)->setPlainText(QStringLiteral("Quarterly review"));
        ed->doc()->storyDoc(static_cast<TextItem *>(slidePage().items[1].get())->storyId)->setPlainText(QStringLiteral("Sales grew in every region\nThree new offices opened\nCosts stayed flat"));
        auto box = std::make_shared<ShapeItem>();
        box->name = QStringLiteral("Growth chart");
        box->rect = QRectF(560, 330, 300, 150);
        box->fill = Fill::solid(ColorRef::rgb(QColor(0x3A, 0x6E, 0xA5)));
        slidePage().items.push_back(box);
        auto pick = [&](const QString &id, const char *action) {
            ed->select(id);
            w.act(action)->trigger();
        };
        pick(slidePage().items[0]->id, "anim.set.entr.fade");
        pick(slidePage().items[1]->id, "anim.set.entr.fly");
        {
            const deck::AnimSequence seq = deck::readAnimations(slidePage());
            deck::AnimSequence two = seq;
            two.effects[0].start = deck::EffectStart::OnClick;
            deck::setByParagraph(two, 1, true, *ed->doc(), slidePage());
            deck::setAnimations(*ed->doc(), slidePage(), two);
        }
        pick(box->id, "anim.set.emph.spin");
        w.act("anim.add.path.shapes")->trigger();
        w.ribbon()->showTab(w.ribbon()->tab(QStringLiteral("Animations")));
        w.showAnimationPane(true);
        w.animationPane()->list()->setCurrentRow(3, QItemSelectionModel::ClearAndSelect);
        QTRY_VERIFY(w.animationPane()->isVisible());
        QApplication::processEvents();
        QCOMPARE(w.animationPane()->rowCount(), 6);
        auto save = [&](const QImage &img, const char *name) {
            QVERIFY(!img.isNull());
            if (!folder.isEmpty()) QVERIFY(img.save(QDir(folder).filePath(QString::fromLatin1(name))));
        };
        save(w.grab().toImage(), "tab-and-pane.png");
        // The gallery, all open.
        auto *gallery = w.ribbon()->findChild<Gallery *>(QStringLiteral("animationGallery"));
        QVERIFY(gallery);
        for (QToolButton *b : gallery->findChildren<QToolButton *>())
            if (b->accessibleName() == QLatin1String("Show all")) b->click();
        QTRY_VERIFY(QApplication::activePopupWidget());
        save(QApplication::activePopupWidget()->grab().toImage(), "gallery.png");
        QApplication::activePopupWidget()->close();
        // Effect Options of the fly in.
        w.animationPane()->list()->setCurrentRow(1, QItemSelectionModel::ClearAndSelect);
        QMenu *menu = nullptr;
        for (QToolButton *b : w.ribbon()->findChildren<QToolButton *>())
            if (b->defaultAction() && b->defaultAction()->objectName() == QLatin1String("ribbon.animEffectOptions") && b->menu()) menu = b->menu();
        QVERIFY(menu);
        menu->popup(QPoint(300, 200));
        QTRY_VERIFY(menu->isVisible());
        save(menu->grab().toImage(), "effect-options-menu.png");
        menu->close();
        // The row menu.
        // The dialogs.
        deck::Anim a = deck::makeAnim(QStringLiteral("entr.fly"), 3);
        a.variant = QStringLiteral("left");
        a.duration = 1500;
        a.delay = 250;
        a.smoothEnd = true;
        for (auto tab : {AnimationOptionsDialog::EffectTab, AnimationOptionsDialog::TimingTab, AnimationOptionsDialog::TextTab}) {
            AnimationOptionsDialog dlg(a, true, tab, &w);
            dlg.show();
            QVERIFY(QTest::qWaitForWindowExposed(&dlg));
            save(dlg.grab().toImage(), tab == AnimationOptionsDialog::EffectTab ? "dialog-effect.png" : tab == AnimationOptionsDialog::TimingTab ? "dialog-timing.png" : "dialog-text.png");
        }
    }

    // A click plays the slide's next step; the slide changes only when the
    // steps are played. Going back goes back a step, to its end state.
    void showPlaysClickStepsBeforeMovingOn()
    {
        auto d = animatedDeck(100);
        LayoutCache cache;
        SlideShow show(d.get(), &cache, 0);
        show.resize(640, 360);
        QCOMPARE(show.stepCount(), 2);
        QCOMPARE(show.step(), 0);
        const QImage start = show.grab().toImage();
        show.next();
        QCOMPARE(show.currentSlide(), 0);
        QVERIFY(show.isPlayingStep());
        QTRY_VERIFY(!show.isPlayingStep());
        QCOMPARE(show.step(), 1);
        QCOMPARE(show.currentSlide(), 0);
        const QImage first = show.grab().toImage();
        QVERIFY(first != start);
        show.next();                       // the body appears at once
        QCOMPARE(show.step(), 2);
        QVERIFY(!show.isPlayingStep());
        const QImage second = show.grab().toImage();
        QVERIFY(second != first);
        show.next();
        QCOMPARE(show.currentSlide(), 1);
        QCOMPARE(show.stepCount(), 0);
        // Back: to the slide as it was left, then a step at a time.
        show.previous();
        QCOMPARE(show.currentSlide(), 0);
        QCOMPARE(show.step(), 2);
        QCOMPARE(show.grab().toImage(), second);
        show.previous();
        QCOMPARE(show.step(), 1);
        QCOMPARE(show.grab().toImage(), first);
        show.previous();
        QCOMPARE(show.step(), 0);
        QCOMPARE(show.grab().toImage(), start);
        show.previous();                   // nothing before the first slide's start
        QCOMPARE(show.currentSlide(), 0);
        QCOMPARE(show.step(), 0);
        // A jump shows the slide at its start.
        show.next();
        QTRY_COMPARE(show.step(), 1);
        show.goTo(2);
        show.goTo(0);
        QCOMPARE(show.step(), 0);
        QCOMPARE(show.grab().toImage(), start);
        // Home does too.
        show.next();
        QTRY_COMPARE(show.step(), 1);
        QTest::keyClick(&show, Qt::Key_Home);
        QCOMPARE(show.step(), 0);
    }

    // A click while an effect plays finishes it at once, and nothing more; a
    // step undone by Back can be played again.
    void showClickDuringAnEffectFinishesIt()
    {
        auto d = animatedDeck(60000);
        LayoutCache cache;
        SlideShow show(d.get(), &cache, 0);
        show.resize(640, 360);
        show.next();
        QVERIFY(show.isPlayingStep());
        QTest::mouseClick(&show, Qt::LeftButton, Qt::NoModifier, QPoint(5, 5));
        QVERIFY(!show.isPlayingStep());
        QCOMPARE(show.step(), 1);
        QCOMPARE(show.currentSlide(), 0);
        // Back in the middle of an effect stops it and takes the step back.
        show.previous();
        QCOMPARE(show.step(), 0);
        show.next();
        QVERIFY(show.isPlayingStep());
        show.previous();
        QVERIFY(!show.isPlayingStep());
        QCOMPARE(show.step(), 0);
        QCOMPARE(show.currentSlide(), 0);
        show.next();
        QVERIFY(show.isPlayingStep());
        // The key does what the click does.
        QTest::keyClick(&show, Qt::Key_Space);
        QVERIFY(!show.isPlayingStep());
        QCOMPARE(show.step(), 1);
    }

    // A slide that does not move on at a click still plays its steps at one.
    void showClickPlaysStepsOnASlideThatIgnoresClicks()
    {
        auto d = animatedDeck(30);
        deck::Transition t;
        t.advanceOnClick = false;
        deck::setTransition(*d->pages[0], t);
        LayoutCache cache;
        SlideShow show(d.get(), &cache, 0);
        show.resize(640, 360);
        QTest::mouseClick(&show, Qt::LeftButton, Qt::NoModifier, QPoint(5, 5));
        QTRY_COMPARE(show.step(), 1);
        QTest::mouseClick(&show, Qt::LeftButton, Qt::NoModifier, QPoint(5, 5));
        QCOMPARE(show.step(), 2);
        QTest::mouseClick(&show, Qt::LeftButton, Qt::NoModifier, QPoint(5, 5));   // all played: the slide ignores it
        QCOMPARE(show.currentSlide(), 0);
        QTest::keyClick(&show, Qt::Key_Right);
        QCOMPARE(show.currentSlide(), 1);
    }

    // A step that starts after or with the previous one with nothing before it
    // starts by itself once the slide, and its transition, is shown.
    void showStartsAutomaticStepsWhenTheSlideIsShown()
    {
        auto d = showDeck(3);
        numberShowShapes(*d->pages[0]);
        numberShowShapes(*d->pages[1]);
        d->pages[0]->props[QStringLiteral("timingXml")] = animTiming(animStep({animGroup(0, {animFadeIn(2, 60, "afterEffect")})}, true) + animStep({animGroup(0, {animAppear(3)})}));
        d->pages[1]->props[QStringLiteral("timingXml")] = animTiming(animStep({animGroup(0, {animFadeIn(2, 60, "withEffect")})}, true));
        deck::setTransition(*d->pages[1], showTransition("fade", 0.25));
        LayoutCache cache;
        SlideShow show(d.get(), &cache, 0);
        show.resize(640, 360);
        QCOMPARE(show.stepCount(), 2);
        QCOMPARE(show.step(), 0);
        QVERIFY(!show.isPlayingStep());       // not before the show is shown
        show.show();
        QTRY_COMPARE(show.step(), 1);
        QVERIFY(!show.isPlayingStep());
        show.next();                          // the click step, not the automatic one
        QCOMPARE(show.step(), 2);
        // The next slide's steps wait for its transition.
        show.next();
        QVERIFY(show.isAnimating());
        QCOMPARE(show.targetSlide(), 1);
        QVERIFY(!show.isPlayingStep());
        QTRY_VERIFY(!show.isAnimating());
        QTRY_COMPARE(show.step(), 1);
        QCOMPARE(show.currentSlide(), 1);
        // A jump starts them too; going back to a slide shows it with its steps played.
        show.goTo(0);
        QTRY_COMPARE(show.step(), 1);
        show.goTo(1);
        QTRY_COMPARE(show.step(), 1);
        show.goTo(0);
        show.next();
        show.next();
        QCOMPARE(show.step(), 2);
        show.next();
        QTRY_COMPARE(show.currentSlide(), 1);
        QTRY_COMPARE(show.step(), 1);
        show.previous();                      // back a step on the slide, then to the one before
        QCOMPARE(show.currentSlide(), 1);
        QCOMPARE(show.step(), 0);
        show.previous();
        QCOMPARE(show.currentSlide(), 0);
        QCOMPARE(show.step(), 2);
        QVERIFY(!show.isPlayingStep());
    }

    // A slide's seconds count from the end of its automatic steps; clicks left
    // unplayed when they are up are skipped.
    void showAdvanceAfterCountsFromTheLastEffect()
    {
        auto d = showDeck(3);
        numberShowShapes(*d->pages[0]);
        d->pages[0]->props[QStringLiteral("timingXml")] = animTiming(animStep({animGroup(0, {animFadeIn(2, 400, "afterEffect")})}, true) + animStep({animGroup(0, {animAppear(3)})}));
        deck::Transition t = showTransition("none", 0.7);
        t.advanceAfter = 0.05;
        deck::setTransition(*d->pages[0], t);
        LayoutCache cache;
        SlideShow show(d.get(), &cache, 0);
        show.resize(640, 360);
        QElapsedTimer sinceShown;
        sinceShown.start();
        show.show();
        QVERIFY(show.isPlayingStep());
        QVERIFY(!show.autoAdvanceActive());    // the effect is playing
        QTRY_VERIFY(show.autoAdvanceActive() || show.currentSlide() == 1);
        QTRY_COMPARE(show.currentSlide(), 1);
        QVERIFY(sinceShown.elapsed() >= 400);
        QCOMPARE(show.step(), 0);              // the second step was skipped
    }

    // A step with only a media call takes no click.
    void showSkipsStepsThatShowNothing()
    {
        auto d = showDeck(2);
        numberShowShapes(*d->pages[0]);
        d->pages[0]->props[QStringLiteral("timingXml")] = animTiming(animSteps({animMediaCall(2)}));
        LayoutCache cache;
        SlideShow show(d.get(), &cache, 0);
        QCOMPARE(show.stepCount(), 0);
        show.next();
        QCOMPARE(show.currentSlide(), 1);
    }

    // Presenter View's Next shows what the next click gives: the slide with its
    // next step played, then the next slide.
    void presenterViewNextShowsTheNextStep()
    {
        auto d = animatedDeck(30);
        LayoutCache cache;
        SlideShow show(d.get(), &cache, 0);
        PresenterView pv(&show);
        QCOMPARE(pv.counterText(), QStringLiteral("Slide 1 of 3"));
        QCOMPARE(pv.nextSlide(), 0);            // the same slide, a click on
        const QImage afterFirst = pv.nextImage();
        QVERIFY(!afterFirst.isNull());
        show.next();
        QTRY_VERIFY(!show.isPlayingStep());
        QCOMPARE(pv.nextSlide(), 0);
        const QImage afterSecond = pv.nextImage();
        QVERIFY(afterSecond != afterFirst);
        show.next();
        QCOMPARE(pv.nextSlide(), 1);            // all played: the next slide
        QVERIFY(pv.nextImage() != afterSecond);
        QCOMPARE(pv.counterText(), QStringLiteral("Slide 1 of 3"));
        show.previous();
        QCOMPARE(show.step(), 1);
        QCOMPARE(pv.nextSlide(), 0);
        QCOMPARE(pv.nextImage(), afterSecond);
        show.previous();
        QCOMPARE(show.step(), 0);
        QCOMPARE(pv.nextImage(), afterFirst);
        // The buttons play steps too.
        pv.findChild<QAbstractButton *>("nextButton")->click();
        QTRY_COMPARE(show.step(), 1);
        pv.grab();
    }

    // The ribbon's preview leaves the slide before as the show leaves it, with
    // its steps played (here the title exits).
    void transitionPreviewLeavesTheSlideBeforeWithItsStepsPlayed()
    {
        auto grabOf = [&](bool animated) {
            auto d = showDeck(2);
            numberShowShapes(*d->pages[0]);
            if (animated) d->pages[0]->props[QStringLiteral("timingXml")] = animTiming(animSteps({animFadeOut(2, 200)}));
            else d->pages[0]->items.erase(d->pages[0]->items.begin());   // the title is gone
            deck::setTransition(*d->pages[1], showTransition("fade", 600));
            QWidget parent;
            parent.resize(480, 300);
            LayoutCache cache;
            TransitionPreview preview(d.get(), &cache, &parent);
            preview.play(1);
            return preview.grab().toImage();
        };
        QCOMPARE(grabOf(true), grabOf(false));
    }

    // The ribbon's preview leaves the slide before as it is without a trigger (the same pictures as a slide with no animation): nothing a click would bring in is left out of it.
    void transitionPreviewLeavesTriggerTargetsAsTheyAre()
    {
        for (const char *type : {"fade", "morph"}) {
            auto grabOf = [&](bool trigger) {
                auto d = showDeck(2);
                numberShowShapes(*d->pages[0]);
                if (trigger) d->pages[0]->props[QStringLiteral("timingXml")] = animTriggerTiming(animSteps({}), {{3, animFadeIn(2, 200)}});
                deck::setTransition(*d->pages[1], showTransition(type, 600));
                QWidget parent;
                parent.resize(480, 300);
                LayoutCache cache;
                TransitionPreview preview(d.get(), &cache, &parent);
                preview.play(1);
                return preview.grab().toImage();
            };
            QVERIFY(grabOf(true) == grabOf(false));
        }
    }

    // A step's frames are drawn from what lies beneath and above the shapes it
    // moves, kept; they come out as drawing the whole slide does.
    void showStepFramesAreTheWholeSlideDrawn()
    {
        auto d = showDeck(2);
        Page &slide = *d->pages[0];
        numberShowShapes(slide);
        d->storyDoc(static_cast<TextItem *>(slide.items[1].get())->storyId)->setPlainText(QStringLiteral("The body of the slide"));
        auto under = std::make_shared<ShapeItem>();
        under->rect = QRectF(40, 60, 500, 300);
        under->fill = Fill::solid(ColorRef::rgb(QColor(220, 230, 250)));
        under->sourceId = 20;
        auto over = std::make_shared<ShapeItem>();
        over->shape = QStringLiteral("ellipse");
        over->rect = QRectF(300, 200, 400, 250);
        over->fill = Fill::solid(ColorRef::rgb(QColor(250, 200, 80)), 0.4);
        over->sourceId = 21;
        slide.items.insert(slide.items.begin(), under);
        slide.items.push_back(over);
        slide.props[QStringLiteral("timingXml")] = animTiming(animSteps({animFlyIn(20, 200), animFadeIn(3, 200), animWipe(21, "wipe(left)", true, 200)}));
        LayoutCache cache;
        SlideShow show(d.get(), &cache, 0);
        const QSize size(640, 360);
        const deck::Timeline tl = deck::playableTimeline(slide);
        const deck::Geometry geometry = deck::geometryOf(*d, slide);
        QCOMPARE(int(tl.steps.size()), 3);
        for (int step = 0; step < 3; ++step)
            for (const double ms : {0.0, 60.0, 150.0, 199.0}) {
                const QImage frame = show.renderView(SlideShow::View{0, step}, ms, size, 1.0);
                const deck::States states = deck::statesAt(tl, geometry, step, ms);
                const QImage whole = renderSlideImage(d.get(), &cache, 0, size, 1.0, Qt::black, &states);
                QCOMPARE(frame.size(), whole.size());
                // (The edges of a shape the step is moving are not made whole pixels as the slide at rest has them: only pixels along edges differ.)
                int differing = 0;
                for (int y = 0; y < frame.height(); ++y)
                    for (int x = 0; x < frame.width(); ++x) {
                        const QRgb a = frame.pixel(x, y), b = whole.pixel(x, y);
                        if (std::max({std::abs(qRed(a) - qRed(b)), std::abs(qGreen(a) - qGreen(b)), std::abs(qBlue(a) - qBlue(b))}) > 2) ++differing;
                    }
                QVERIFY2(differing <= frame.width() * frame.height() / 50, qPrintable(QStringLiteral("step %1 at %2 ms differs in %3 pixels").arg(step).arg(ms).arg(differing)));
            }
        // It moves: the frames are not all one picture.
        QVERIFY(show.renderView(SlideShow::View{0, 0}, 0, size, 1.0) != show.renderView(SlideShow::View{0, 0}, 150, size, 1.0));
    }

    // A shape that moves slowly keeps its width in every frame of the step: while it moves its edges are not made whole pixels (they would breathe between 20 and
    // 21 pixels), and the frame where it has stopped is drawn with whole-pixel edges, as the slide at rest is.
    void aSlowMoveKeepsItsWidthInEveryFrame()
    {
        auto d = showDeck(2);
        Page &slide = *d->pages[0];
        auto box = std::make_shared<ShapeItem>();
        box->rect = QRectF(100.3, 300.4, 50.3, 40.3);
        box->fill = Fill::solid(ColorRef::rgb(Qt::black));
        box->stroke = Stroke();
        box->sourceId = 30;
        slide.items.push_back(box);
        const double share = 2.0 / d->pageSize().width();   // (two points over the step)
        const QByteArray path = QByteArray("M 0 0 L ") + QByteArray::number(share, 'f', 6) + " 0 E";
        slide.props[QStringLiteral("timingXml")] = animTiming(animSteps({animPath(30, 4000, path.constData())}));
        LayoutCache cache;
        SlideShow show(d.get(), &cache, 0);
        const QSize size(640, int(std::lround(640 * d->pageSize().height() / d->pageSize().width())));   // (the slide fills it: no bars)
        const double ratio = 1.25;
        QVector<double> widths;
        for (int k = 0; k < 40; ++k) {
            const QImage frame = show.renderView(SlideShow::View{0, 0}, k * 100.0, size, ratio);
            const double sy = frame.height() / d->pageSize().height();
            const int row = int((box->rect.center().y()) * sy);
            double ink = 0;
            for (int x = 0; x < frame.width(); ++x) ink += (255 - qGray(frame.pixel(x, row))) / 255.0;
            widths << ink;
        }
        QVERIFY2(widths.first() > 10, "the shape is drawn");
        const auto range = std::minmax_element(widths.begin(), widths.end());
        QVERIFY2(*range.second - *range.first < 0.2, qPrintable(QStringLiteral("its width ran from %1 to %2 pixels").arg(*range.first).arg(*range.second)));
        // At rest (the step played) it has whole-pixel edges.
        const QImage rest = show.renderView(SlideShow::View{0, 0}, -1, size, ratio);
        const int row = int(box->rect.center().y() * rest.height() / d->pageSize().height());
        int partial = 0;
        for (int x = 0; x < rest.width(); ++x) {
            const int g = qGray(rest.pixel(x, row));
            partial += g > 0 && g < 255;
        }
        QCOMPARE(partial, 0);
    }

    // Prints what a frame of an effect costs on a busy slide, against drawing the slide whole.
    void showStepFrameTimes()
    {
        auto d = showDeck(2);
        Page &slide = *d->pages[0];
        QStringList lines;
        for (int k = 0; k < 8; ++k) lines << QStringLiteral("Point %1 of the slide, with enough words to fill a line of the body text").arg(k + 1);
        d->storyDoc(static_cast<TextItem *>(slide.items[1].get())->storyId)->setPlainText(lines.join('\n'));
        for (int k = 0; k < 5; ++k) {
            auto shape = std::make_shared<ShapeItem>();
            shape->shape = k % 2 ? QStringLiteral("ellipse") : QStringLiteral("roundRect");
            shape->rect = QRectF(40 + k * 170, 330, 160, 150);
            shape->fill = Fill::gradient(ColorRef::rgb(QColor(40 + k * 50, 90, 180)), ColorRef::rgb(QColor(240, 200 - k * 30, 60)), 45 + k * 30);
            shape->fx.shadow.on = k == 0;
            shape->sourceId = 10 + k;
            slide.items.push_back(shape);
        }
        slide.props[QStringLiteral("timingXml")] = animTiming(animSteps({animFadeIn(14, 500), animFlyIn(10, 500)}));
        LayoutCache cache;
        SlideShow show(d.get(), &cache, 0);
        const QSize size(1920, 1080);
        const deck::Timeline tl = deck::playableTimeline(slide);
        const deck::Geometry geometry = deck::geometryOf(*d, slide);
        auto millis = [](const std::function<void()> &f) {
            QElapsedTimer t;
            t.start();
            f();
            return t.nsecsElapsed() / 1e6;
        };
        QStringList line;
        for (int step = 0; step < 2; ++step) {
            const double first = millis([&] { show.renderView(SlideShow::View{0, step}, 0, size, 1.0); });
            QVector<double> frames, wholes;
            for (int i = 1; i <= 7; ++i) {
                frames << millis([&] { show.renderView(SlideShow::View{0, step}, i * 60.0, size, 1.0); });
                const deck::States states = deck::statesAt(tl, geometry, step, i * 60.0);
                wholes << millis([&] { renderSlideImage(d.get(), &cache, 0, size, 1.0, Qt::black, &states); });
            }
            std::sort(frames.begin(), frames.end());
            std::sort(wholes.begin(), wholes.end());
            line << QStringLiteral("step %1: kept layers %2 ms, a frame %3 ms, the whole slide %4 ms").arg(step + 1).arg(first, 0, 'f', 1).arg(frames[3], 0, 'f', 1).arg(wholes[3], 0, 'f', 1);
        }
        qInfo().noquote() << QStringLiteral("SHOWTIMES 1920x1080 effects:") << line.join(QStringLiteral(", "));
    }

    // The window: the ribbon builds from its file with nothing missing, and
    // the slide commands are steps that undo.
    void windowSlideCommands()
    {
        DeckWindow w;
        QVERIFY2(w.ribbonErrors().isEmpty(), qPrintable(w.ribbonErrors()));
        Editor *ed = w.editor();
        QCOMPARE(w.slidesPane()->count(), 1);
        w.newSlide();
        QCOMPARE(int(ed->doc()->pages.size()), 2);
        QCOMPARE(ed->currentPage(), 1);
        QCOMPARE(deck::layoutType(*ed->doc()->masterFor(*ed->doc()->pages[1])), QStringLiteral("obj"));   // content after a title slide
        QTRY_COMPARE(w.slidesPane()->count(), 2);
        w.duplicateSlide();
        QCOMPARE(int(ed->doc()->pages.size()), 3);
        w.toggleHidden();
        QVERIFY(ed->doc()->pages[2]->hidden);
        w.setLayout(QStringLiteral("titleOnly"));
        QCOMPARE(deck::layoutType(*ed->doc()->masterFor(*ed->doc()->pages[2])), QStringLiteral("titleOnly"));
        ed->undo();
        ed->undo();
        ed->undo();
        QCOMPARE(int(ed->doc()->pages.size()), 2);
        w.deleteSlide();
        QCOMPARE(int(ed->doc()->pages.size()), 1);
        w.deleteSlide();   // the last slide stays
        QCOMPARE(int(ed->doc()->pages.size()), 1);
        // Notes typed in the pane reach the slide as an undo step.
        QTest::keyClicks(w.notesPane(), QStringLiteral("Remember the demo"));
        QVERIFY(w.notesPane()->hasTyping());
        w.notesPane()->commit();
        QCOMPARE(deck::notesText(*ed->doc(), *ed->doc()->pages[0]), QStringLiteral("Remember the demo"));
        ed->undo();
        QCOMPARE(deck::notesText(*ed->doc(), *ed->doc()->pages[0]), QString());
        QCOMPARE(w.notesPane()->toPlainText(), QString());   // the pane shows the undone notes
        w.newSlide();   // and moving on doesn't write them back
        QCOMPARE(deck::notesText(*ed->doc(), *ed->doc()->pages[0]), QString());
        ed->markSaved();
    }
};

JP_TEST_CLASS(DeckAnimationTests)
#include "tst_deck_animation.moc"
