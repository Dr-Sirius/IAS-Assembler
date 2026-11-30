PROGRAM := iasm
CXX := g++
CXXFLAGS := -std=c++23

LINK.o := $(CXX)

.PHONY: all clean handin

asm: asm.cpp
	$(CXX) $(CXXFLAGS) -o $(PROGRAM) asm.cpp

all : main run

clean :
	rm -f asm.o 

run:
	./${PROGRAM}
