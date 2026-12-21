QT       += core gui
QT       += serialport
QT       += network mqtt
QT       += concurrent
greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

CONFIG += c++17

# You can make your code fail to compile if it uses deprecated APIs.
# In order to do so, uncomment the following line.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

SOURCES += \
    canopen.cpp \
    main.cpp \
    modbus.cpp \
    mqtt.cpp \
    pinecam.cpp

HEADERS += \
    canopen.h \
    modbus.h \
    mqtt.h \
    pinecam.h

FORMS += \
    canopen.ui \
    modbus.ui \
    mqtt.ui

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target

RESOURCES += \
    images.qrc

RC_ICONS = images/logo.ico


INCLUDEPATH += $$PWD
INCLUDEPATH += $$PWD/CandleApiDriver
include($$PWD/CandleApiDriver/CandleApiDriver.pri)

