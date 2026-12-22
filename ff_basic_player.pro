#-------------------------------------------------
#
# Project created by QtCreator 2026-04-02T15:33:58
#
#-------------------------------------------------

QT       += core gui multimedia

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

TARGET = QuadPlayer
TEMPLATE = app

# The following define makes your compiler emit warnings if you use
# any feature of Qt which has been marked as deprecated (the exact warnings
# depend on your compiler). Please consult the documentation of the
# deprecated API in order to know how to port your code away from it.
DEFINES += QT_DEPRECATED_WARNINGS

# You can also make your code fail to compile if you use deprecated APIs.
# In order to do so, uncomment the following line.
# You can also select to disable deprecated APIs only up to a certain version of Qt.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

CONFIG += c++11
CONFIG -= console

SOURCES += \
        main.cpp \
        mainwindow.cpp \
        decoderthread.cpp \
        playerwidget.cpp 

HEADERS += \
        mainwindow.h \
        decoderthread.h \
        playerwidget.h

FORMS += \
        mainwindow.ui

# ffmpeg library configuration
INCLUDEPATH += F:/share/projects/util/ffmpeg/lib_ffmpeg-4.1.1-win64/include
INCLUDEPATH += C:/Qt/Qt5.12.0/5.12.0/mingw73_64/include
INCLUDEPATH += C:/Qt/Qt5.12.0/5.12.0/mingw73_64/include/QtCore
INCLUDEPATH += C:/Qt/Qt5.12.0/5.12.0/mingw73_64/include/QtGui
INCLUDEPATH += C:/Qt/Qt5.12.0/5.12.0/mingw73_64/include/QtWidgets
LIBS += -LF:/share/projects/util/ffmpeg/lib_ffmpeg-4.1.1-win64/lib -llibavformat -llibavcodec -llibavutil -llibswscale -llibswresample

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target
