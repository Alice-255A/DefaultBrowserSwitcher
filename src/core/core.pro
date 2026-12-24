QT = core
TEMPLATE = lib
TARGET = core
CONFIG += staticlib c++17

QMAKE_CXXFLAGS += -finput-charset=UTF-8 -fexec-charset=UTF-8 -Wall -Wextra
DEFINES += UNICODE _UNICODE

HEADERS += \
    BrowserDiscovery.h \
    BrowserModels.h \
    CommandBuilder.h \
    LanguageResolver.h \
    RegistryBackend.h \
    ShortcutParser.h \
    StateStore.h \
    BrowserSwitchService.h

SOURCES += \
    BrowserDiscovery.cpp \
    CommandBuilder.cpp \
    LanguageResolver.cpp \
    RegistryBackend.cpp \
    ShortcutParser.cpp \
    StateStore.cpp \
    BrowserSwitchService.cpp

LIBS += -lole32 -lshell32 -ladvapi32 -luuid
