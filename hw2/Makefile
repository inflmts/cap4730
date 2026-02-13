CFLAGS := -Wall -lpng -lz -lm

rt: main.c
	gcc -Wall -o $@ $< -lpng -lz -lm -O2

rtb: main.c
	gcc -Wall -o $@ $< -lm -O2 -DNO_PNG

test.png: rt
	./rt $@

test-orth.png: rt
	./rt -orth $@

animation.mp4: rt
	./rt -animate | ffmpeg -y -loglevel warning \
		-f rawvideo -pixel_format rgb24 -video_size 384x256 \
		-i - $@

dist: hw2.tar.gz

hw2.tar.gz: README Makefile main.c report.pdf
	tar -czf $@ $^

help: rt
	@./rt -help

.PHONY: dist help
