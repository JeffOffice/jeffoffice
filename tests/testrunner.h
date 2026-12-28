// What the test programs share: each test class registers itself here (JP_TEST_CLASS, after the class),
// and the program's main() (in testrunner.cpp) runs the classes one after another in one process.
//   program --classes          lists the classes
//   program --part k/n         runs part k of n of every class's test functions (dealt by the weights of a class that has some)
//   program --class Name       runs only that class (more than one --class are allowed)
// Every other argument goes to QtTest, which runs each class as if it were the whole program: the
// options (-v1, -silent, -o file,txt) apply to every class, and test function names run in the class
// that has them. tools/runtests.sh runs the classes of a program as parallel processes.
#pragma once

#include <QObject>

namespace jptest {

using Factory = QObject *(*)();

struct Registrar {
    Registrar(const char *name, Factory make);
};

// The seconds of a class's slowest test functions, in milliseconds, for --part k/n to deal the functions by (a function not listed weighs defaultMs).
// A class with no table is dealt every n-th function in the order they are declared.
struct FunctionWeight {
    const char *name;
    int ms;
};
struct WeightsRegistrar {
    WeightsRegistrar(const char *className, const FunctionWeight *weights, int count, int defaultMs);
};

} // namespace jptest

#define JP_TEST_CLASS(Class) \
    static jptest::Registrar jpTestRegistrar##Class(#Class, []() -> QObject * { return new Class; });

// (after the class: the table is a list of {"function", milliseconds}; see tests/write/review_weights.inc)
#define JP_TEST_WEIGHTS(Class, Table, DefaultMs) \
    static jptest::WeightsRegistrar jpTestWeights##Class(#Class, Table, int(sizeof(Table) / sizeof(Table[0])), DefaultMs);
