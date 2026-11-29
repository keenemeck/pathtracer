CXX = g++
INCLUDES = -I./include/ -I/usr/local/include
CXXFLAGS = -std=c++17 -O3 -march=native -ffast-math -flto=auto \
           -funroll-loops -fno-exceptions -fno-rtti -fopenmp
LDFLAGS = -L/usr/local/lib -lOpenImageDenoise

.PHONY: run clean

main: main.cpp $(wildcard include/*.h)
	$(CXX) $(CXXFLAGS) $(INCLUDES) main.cpp -o main $(LDFLAGS)

run: main
	./main > images/image.ppm

clean:
	rm -f main