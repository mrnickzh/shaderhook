rwildcard = $(foreach d,$(wildcard $(1:=/*)),$(call rwildcard,$d,$2) $(filter $(subst *,%,$2),$d))

CXXC = g++
CC = gcc
CXXFLAGS = -Wall -Wextra -O2 -DMINHOOK_USE_CXX_EXCEPTION -Iminhook/include -Iminhook/src -Iminhook/src/hde
LDFLAGS = -shared -static -static-libgcc -static-libstdc++

CPP_SRCS := $(wildcard *.cpp)
C_SRCS := $(call rwildcard,minhook,*.c) $(call rwildcard,utils,*.c)
OBJS := $(CPP_SRCS:.cpp=.o) $(C_SRCS:.c=.o)
TARGET := mylib.dll

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXXC) $(OBJS) -o $@ $(LDFLAGS)

%.o: %.cpp
	$(CXXC) $(CXXFLAGS) -c $< -o $@

%.o: %.c
	$(CC) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)
	
.PHONY: all clean
