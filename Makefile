# Compiler and flags
CXX = g++
CXXFLAGS = -std=c++20
LDFLAGS = -L. -pthread -ldl -lm

# Libraries (grouped)
LIBS = -Wl,--start-group \
       -lKaiTaurusMidProcessingLib \
       -lRevealSDK \
       -lppl \
       -lopencv_reg \
       -lopencv_imgcodecs \
       -lopencv_imgproc \
       -lopencv_core \
       -lz \
       -ltbb \
       -ltbbmalloc \
       -lssl \
       -lcrypto \
       -Wl,--end-group

# Target executable
TARGET = test

# Source files
SOURCES = test.cpp

# Object files
OBJECTS = $(SOURCES:.cpp=.o)

# Default target
all: $(TARGET)

# Link the executable
$(TARGET): $(OBJECTS)
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS) $(LIBS)

# Compile source files to object files
%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Clean build artifacts
clean:
	rm -f $(OBJECTS) $(TARGET)

# Phony targets
.PHONY: all clean
