# Llama Slate: a small control panel for the local llama.cpp servers (router + embedder).
# Build: scripts\build.bat (output stays in build\, Qt runtime deployed next to the exe).

TEMPLATE = app
TARGET   = LlamaSlate
QT      += quick qml quickcontrols2 network svg
CONFIG  += c++17
CONFIG  -= debug_and_release
DESTDIR  = release
OBJECTS_DIR = obj
MOC_DIR  = moc
RCC_DIR  = rcc

INCLUDEPATH += src

HEADERS += \
    src/Backend.h \
    src/ConfigReader.h \
    src/Diagnostics.h \
    src/FakeLlama.h \
    src/GpuMonitor.h \
    src/LineGraph.h \
    src/ProcMonitor.h \
    src/SelfTest.h \
    src/SingleInstance.h

SOURCES += \
    src/main.cpp \
    src/Backend.cpp \
    src/ConfigReader.cpp \
    src/Diagnostics.cpp \
    src/FakeLlama.cpp \
    src/GpuMonitor.cpp \
    src/LineGraph.cpp \
    src/ProcMonitor.cpp \
    src/SelfTest.cpp \
    src/SingleInstance.cpp

RESOURCES += qml.qrc

win32:RC_ICONS = branding/llamaslate.ico
win32:LIBS    += -luser32 -lshell32 -ldbghelp -ladvapi32
win32:QMAKE_TARGET_DESCRIPTION = "Llama Slate"
VERSION = 0.1.0
