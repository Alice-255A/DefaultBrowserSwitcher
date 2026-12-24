QT += core gui widgets
TEMPLATE = app
TARGET = DefaultBrowserSwitcher
CONFIG += c++17 windows

QMAKE_CXXFLAGS += -finput-charset=UTF-8 -fexec-charset=UTF-8 -Wall -Wextra
DEFINES += UNICODE _UNICODE

INCLUDEPATH += $$PWD/../core

CONFIG(debug, debug|release) {
    CORE_OUT_DIR = $$OUT_PWD/../core/debug
} else {
    CORE_OUT_DIR = $$OUT_PWD/../core/release
}

LIBS += -L$$CORE_OUT_DIR -lcore -lole32 -lshell32 -ladvapi32 -luuid -luser32
PRE_TARGETDEPS += $$CORE_OUT_DIR/libcore.a

HEADERS += \
    GroupEditorDialog.h \
    IconHelper.h \
    LocalizationManager.h \
    MainWindow.h \
    ShortcutEditorDialog.h \
    ShortcutItemDelegate.h \
    StyleSheet.h

SOURCES += \
    GroupEditorDialog.cpp \
    IconHelper.cpp \
    LocalizationManager.cpp \
    MainWindow.cpp \
    ShortcutEditorDialog.cpp \
    ShortcutItemDelegate.cpp \
    main.cpp

RESOURCES += \
    icons.qrc \
    translations.qrc

TRANSLATIONS += \
    ../../translations/app_zh_CN.ts \
    ../../translations/app_zh_TW.ts \
    ../../translations/app_ar.ts \
    ../../translations/app_fr.ts \
    ../../translations/app_ru.ts \
    ../../translations/app_es.ts

RC_FILE = app.rc
