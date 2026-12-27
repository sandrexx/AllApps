PKG       := allapps
COMPS     := main
main_KIND := app
main_SRCS := main.c
main_LDS  := app.ld
include ../../CECDockSDK/sdk/dock.mk
