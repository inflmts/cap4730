rt: main.c
	gcc -Wall -o $@ $< -lm -O2

# Images

images: \
	basic.bmp \
	basic-orth.bmp \
	shading.bmp shading-left.bmp \
	shadows.bmp shadows-left.bmp \
	final.bmp final-left.bmp final-below.bmp

orth.bmp: rt
	./rt -orth $@

basic.bmp: rt
	./rt -noshade $@

basic-orth.bmp: rt
	./rt -noshade -orth $@

shading.bmp: rt
	./rt -noshadows -norecurse $@

shading-left.bmp: rt
	./rt -noshadows -norecurse -left $@

shadows.bmp: rt
	./rt -norecurse $@

shadows-left.bmp: rt
	./rt -norecurse -left $@

final.bmp: rt
	./rt $@

final-left.bmp: rt
	./rt -left $@

final-below.bmp: rt
	./rt -below $@

# Videos

anim.mp4: rt
	./rt -animate $@

anim-high.mp4: rt
	./rt -animate -high | ffmpeg -y -loglevel warning -f rawvideo \
		-pixel_format rgb24 -video_size 512x512 -framerate 5 \
		-i - $@

# Miscellaneous

dist: hw2.tar.gz

hw2.tar.gz: README Makefile main.c report.pdf
	tar -czf $@ $^

report.pdf: report.html images
	chromium --headless --disable-gpu --print-to-pdf=$@ \
	--no-pdf-header-footer $< >/dev/null 2>&1

clean:
	rm -f rt report.pdf *.bmp *.mp4 *.png *.tar.gz

help: rt
	@./rt -help

.PHONY: images dist clean help
