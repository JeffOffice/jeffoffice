#pragma once
// The one question asked before a print or an export when pictures in the document are too complex to draw (each stands in the page as a gray box, as it does on screen, and its own
// bytes stay in the file): it says how many, and offers to go on or to cancel. The same words in all four programs; each program counts its own pictures and asks before the job
// starts, never once for each page. A test stands in for the box with a function.

#include <functional>

class QString;
class QWidget;

namespace jp {

enum class GrayBoxJob { Print, Export };

// True to go on. Nothing is asked, and the answer is true, when `count` is 0.
bool askGrayBoxes(QWidget *parent, int count, GrayBoxJob job);

// What the question says (a counted message).
QString grayBoxQuestion(int count, GrayBoxJob job);

// A test's answer, given what the box would be asked. An empty function asks as usual.
void setGrayBoxStandIn(const std::function<bool(int count, GrayBoxJob job)> &standIn);

// How many times the question was put (a standing-in function's too), for tests.
int grayBoxQuestionsAsked();

} // namespace jp
