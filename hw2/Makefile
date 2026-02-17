rt: main.c
	gcc -Wall -o $@ $< -lm -O2

# Images

images = \
	basic.bmp basic2.bmp \
	basic-orth.bmp basic-orth2.bmp \
	matte.bmp matte2.bmp \
	shading.bmp shading2.bmp \
	shadows.bmp shadows2.bmp \
	final.bmp final2.bmp final3.bmp final4.bmp

images: $(images)

basic.bmp: rt
	./rt -basic $@

basic2.bmp: rt
	./rt -basic -left $@

basic-orth.bmp: rt
	./rt -basic -orth $@

basic-orth2.bmp: rt
	./rt -basic -orth -left $@

matte.bmp: rt
	./rt -noshadows -norecurse -matte $@

matte2.bmp: rt
	./rt -noshadows -norecurse -matte -left $@

shading.bmp: rt
	./rt -noshadows -norecurse $@

shading2.bmp: rt
	./rt -noshadows -norecurse -left $@

shadows.bmp: rt
	./rt -norecurse $@

shadows2.bmp: rt
	./rt -norecurse -left $@

final.bmp: rt
	./rt $@

final2.bmp: rt
	./rt -left $@

final3.bmp: rt
	./rt -back $@

final4.bmp: rt
	./rt -below $@

# Videos

fast.mp4: rt
	./rt -animate $@

hd.mp4: rt
	./rt -animate -hd -60fps $@

# Miscellaneous

dist: hw2.tar.gz

hw2.tar.gz: README Makefile main.c report.pdf hd.mp4
	tar -czf $@ $^

report.pdf: report.html $(images)
	chromium --headless --disable-gpu --print-to-pdf=$@ \
	--no-pdf-header-footer $< >/dev/null 2>&1

clean:
	rm -f rt report.pdf *.bmp *.mp4 *.png *.tar.gz

help: rt
	@./rt -help

.PHONY: images dist clean help
