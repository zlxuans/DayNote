PKG = Qt5Widgets Qt5Sql Qt5DBus Qt5Network x11 gio-2.0
CXXFLAGS = -std=c++17 -fPIC -O2 -ffunction-sections -fdata-sections -Wl,--gc-sections -DDAYNOTE_ICU70 -Wall -Wextra -Wno-deprecated-declarations $(shell pkg-config --cflags $(PKG))
build/daynote: Makefile src/* build/assets.cpp
	$(CXX) $(CXXFLAGS) src/main.cpp build/assets.cpp -o $@ $(shell pkg-config --libs $(PKG)) -l:libicui18n.so.70 -s
build/assets.cpp: assets/* src/cloud.py
	mkdir -p build
	rcc assets/app.qrc -o $@
test: build/daynote
	QT_QPA_PLATFORM=offscreen $< --test
deb: build/daynote
	./package.sh
