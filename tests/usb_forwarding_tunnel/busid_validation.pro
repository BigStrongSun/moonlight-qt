QT += core network
QT -= gui
CONFIG += c++17 console
CONFIG -= app_bundle
TARGET = usb_busid_validation
TEMPLATE = app
SOURCES += busid_validation.cpp ../../app/backend/usbforwardingtunnel.cpp
HEADERS += ../../app/backend/usbforwardingtunnel.h
