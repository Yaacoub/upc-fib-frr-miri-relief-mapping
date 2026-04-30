# Author: Marc Comino 2020. Modified by Imanol Munoz-Pandiella 2022.

QT       += opengl widgets openglwidgets

TARGET = ReliefMapping
TEMPLATE = app

CONFIG += c++14
CONFIG(release, release|debug):QMAKE_CXXFLAGS += -Wall -O2

CONFIG(release, release|debug):DESTDIR = $$PWD/release/
CONFIG(release, release|debug):OBJECTS_DIR = $$PWD/release/
CONFIG(release, release|debug):MOC_DIR = $$PWD/release/
CONFIG(release, release|debug):UI_DIR = $$PWD/release/

CONFIG(debug, release|debug):DESTDIR = $$PWD/debug/
CONFIG(debug, release|debug):OBJECTS_DIR = $$PWD/debug/
CONFIG(debug, release|debug):MOC_DIR = $$PWD/debug/
CONFIG(debug, release|debug):UI_DIR = $$PWD/debug/

win32{
    LIBS += -lOpenGL32
}

macx{
    INCLUDEPATH += /opt/homebrew/include
    # Work around Qt on Apple Silicon requiring __yield() declaration.
    QMAKE_CXXFLAGS += -include arm_acle.h
    # Silence Apple's OpenGL deprecation warnings (OpenGL is still used for this assignment).
    DEFINES += GL_SILENCE_DEPRECATION
}

SOURCES += \
    triangle_mesh.cc \
    mesh_io.cc \
    main.cc \
    main_window.cc \
    glwidget.cc \
    camera.cc \
    tiny_obj_loader.cc

HEADERS  += \
    triangle_mesh.h \
    mesh_io.h \
    main_window.h \
    glwidget.h \
    camera.h \
    tiny_obj_loader.h

FORMS    += \
    main_window.ui

OTHER_FILES +=

DISTFILES += \
    shaders/README.md \
    shaders/mesh.frag \
    shaders/mesh.vert

# Copy shaders to release folder
CONFIG(release, release|debug) {
    shader_copy.commands = $(COPY_DIR) \"$$PWD/shaders\" \"$$PWD/release/\"
    shader_copy.target = copy_shaders
    QMAKE_EXTRA_TARGETS += shader_copy
    POST_TARGETDEPS += copy_shaders
}
