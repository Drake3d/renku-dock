## SPDX-License-Identifier: MIT
## Builds Dock on RenkuOS itself with the makefile-engine: run `make`.
## The preference panel has its own: `make -f Makefile.preferences`.
## ./install.sh builds and installs both.

NAME = Dock
TYPE = APP
APP_MIME_SIG = application/x-vnd.Renku-Dock

SRCS = \
	src/DockApp.cpp \
	src/DockWindow.cpp \
	src/preferences/DockSettingsWindow.cpp \
	src/preferences/IconChoiceView.cpp \
	src/model/DockIcons.cpp \
	src/model/DockItem.cpp \
	src/model/DockSettings.cpp \
	src/views/DockView.cpp
RDEFS = resources/Dock.rdef

LOCAL_INCLUDE_PATHS = src src/model src/preferences src/views

LIBS = be localestub $(STDCPPLIBS)
SYSTEM_INCLUDE_PATHS = $(shell findpaths -e B_FIND_PATH_HEADERS_DIRECTORY \
	private/interface)

OPTIMIZE := FULL
WARNINGS = ALL

## Include the Makefile-Engine
DEVEL_DIRECTORY := \
	$(shell findpaths -r "makefile_engine" B_FIND_PATH_DEVELOP_DIRECTORY)
include $(DEVEL_DIRECTORY)/etc/makefile-engine
