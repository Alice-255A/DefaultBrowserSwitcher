QT = core testlib
TEMPLATE = app
TARGET = tst_core
CONFIG += c++17 console testcase
CONFIG -= app_bundle

QMAKE_CXXFLAGS += -finput-charset=UTF-8 -fexec-charset=UTF-8 -Wall -Wextra
DEFINES += UNICODE _UNICODE

INCLUDEPATH += $$PWD/../src/core

CONFIG(debug, debug|release) {
    CORE_OUT_DIR = $$OUT_PWD/../src/core/debug
} else {
    CORE_OUT_DIR = $$OUT_PWD/../src/core/release
}

LIBS += -L$$CORE_OUT_DIR -lcore -lole32 -lshell32 -ladvapi32 -luuid
PRE_TARGETDEPS += $$CORE_OUT_DIR/libcore.a

SOURCES += tst_core.cpp
