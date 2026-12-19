# make        : biên dịch tất cả
# make clean  : xoá file đã biên dịch
CXX      = g++
CXXFLAGS = -O2 -std=c++17 -Wall
LIBS     = -lsqlite3
CORE     = audio.o fingerprint.o database.o matcher.o

all: fp fpeval test_fingerprint

fp: fp.o $(CORE) oled.o
	$(CXX) -o $@ $^ $(LIBS)

fpeval: fpeval.o $(CORE)
	$(CXX) -o $@ $^ $(LIBS)

test_fingerprint: test_fingerprint.o audio.o fingerprint.o
	$(CXX) -o $@ $^

%.o: %.cpp *.h
	$(CXX) $(CXXFLAGS) -c $<

clean:
	rm -f *.o fp fpeval test_fingerprint
