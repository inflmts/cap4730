a.out: main.cpp
	g++ -o $@ -lglfw -lGLEW -lGL $<

test: a.out
	./a.out

hw1.tar.gz: README Makefile main.cpp report.pdf
	tar -czf $@ $^

dist: hw1.tar.gz

.PHONY: test dist
