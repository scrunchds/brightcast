QT += core gui qml quick quickcontrols2 multimedia testlib dbus network
CONFIG += c++17 console testcase
TEMPLATE = app
TARGET = brightcast_tests
DESTDIR = ../build/tests
OBJECTS_DIR = ../build/tests/obj
MOC_DIR = ../build/tests/moc
RCC_DIR = ../build/tests/rcc

SOURCES += \
    brightcast_tests.cpp \
    ../src/backend.cpp \
    ../src/theme.cpp \
    ../src/scene.cpp \
    ../src/filter.cpp \
    ../src/pixyhid.cpp \
    ../src/brightcastdevice.cpp \
    ../src/portalfilepicker.cpp \
    ../src/translator.cpp \
    ../src/cli.cpp \
    ../src/ai/tracker.cpp

HEADERS += \
    ../src/backend.h \
    ../src/theme.h \
    ../src/scene.h \
    ../src/filter.h \
    ../src/pixyhid.h \
    ../src/brightcastdevice.h \
    ../src/portalfilepicker.h \
    ../src/translator.h \
    ../src/cli.h \
    ../src/ai/tracker.h

INCLUDEPATH += ../src ../src/ai
RESOURCES += ../src/resources.qrc
QMAKE_CXXFLAGS += -Wall -Wextra -Wpedantic
