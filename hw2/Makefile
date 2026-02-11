rt: main.c
	gcc -Wall -o $@ $< -lpng -lz -lm

dist: hw2.tar.gz

hw2.tar.gz: README Makefile main.c report.pdf
	tar -czf $@ $^

test: test.png
	@xdg-open $<

test.png: rt
	./rt $@

help: rt
	@./rt -help

.PHONY: dist test help
