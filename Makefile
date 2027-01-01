CXX       := g++
WINDRES   := windres
CXXFLAGS  := -std=c++17 -Wall -Wextra -Wpedantic -Iinclude
GUI_FLAGS := -DUNICODE -D_UNICODE -mwindows
GUI_LIBS  := -lgdiplus -lole32 -lshell32 -lcomctl32 -lcomdlg32 -lgdi32 -luser32

CLI_TARGET := inventory
GUI_TARGET := inventory-gui
CORE_SRCS  := src/Inventory.cpp src/ReportsAndBarcode.cpp
CLI_SRCS   := src/main.cpp $(CORE_SRCS)
GUI_SRCS   := src/gui_main.cpp $(CORE_SRCS)
RC_SRC     := resources/app.rc
RC_OBJ     := resources/app.o
NO_MAN_DIR := resources/no-default-manifest

.PHONY: all cli gui run run-gui clean

all: cli gui

cli: $(CLI_TARGET)

$(CLI_TARGET): $(CLI_SRCS)
	$(CXX) $(CXXFLAGS) -o $(CLI_TARGET) $(CLI_SRCS)

gui: $(RC_OBJ) $(NO_MAN_DIR)/default-manifest.o $(GUI_SRCS)
	$(CXX) $(CXXFLAGS) $(GUI_FLAGS) -B$(NO_MAN_DIR)/ -o $(GUI_TARGET) $(GUI_SRCS) $(RC_OBJ) $(GUI_LIBS)

$(RC_OBJ): $(RC_SRC) resources/app.manifest
	$(WINDRES) $(RC_SRC) -O coff -o $(RC_OBJ)

$(NO_MAN_DIR)/default-manifest.o:
	mkdir -p $(NO_MAN_DIR)
	: > $(NO_MAN_DIR)/default-manifest.o

run: cli
	./$(CLI_TARGET)

run-gui: gui
	./$(GUI_TARGET)

clean:
	rm -rf $(CLI_TARGET) $(CLI_TARGET).exe $(GUI_TARGET) $(GUI_TARGET).exe $(RC_OBJ) $(NO_MAN_DIR)
