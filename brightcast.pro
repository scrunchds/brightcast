QT += core gui quick qml quickcontrols2 multimedia widgets svg waylandclient dbus network
CONFIG += c++17
TEMPLATE = app
TARGET = brightcast
DESTDIR = $$PWD/build
OBJECTS_DIR = $$PWD/build/obj
MOC_DIR = $$PWD/build/moc
RCC_DIR = $$PWD/build/rcc
UI_DIR = $$PWD/build/ui

SOURCES += \
    src/main.cpp \
    src/backend.cpp \
    src/theme.cpp \
    src/scene.cpp \
    src/filter.cpp \
    src/pixyhid.cpp \
    src/brightcastdevice.cpp \
    src/portalfilepicker.cpp \
    src/translator.cpp \
    src/cli.cpp \
    src/ai/tracker.cpp

HEADERS += \
    src/backend.h \
    src/theme.h \
    src/scene.h \
    src/filter.h \
    src/pixyhid.h \
    src/brightcastdevice.h \
    src/portalfilepicker.h \
    src/translator.h \
    src/cli.h \
    src/ai/tracker.h

RESOURCES += src/resources.qrc

INCLUDEPATH += src src/ai
QMAKE_CXXFLAGS += -Wall -Wextra -Wpedantic
