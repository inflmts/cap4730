model: main.c
	gcc -Wall -O2 -o $@ $< -lglfw -lGLEW -lGL -lm

test: model
	./model

dist: hw4.tar.gz

hw4.tar.gz: \
	README Makefile report.pdf \
	main.c shader.glsl \
	cage.obj cow.obj venus.obj pawn.obj flowers.obj
	tar -czhf $@ $^

report.pdf: report.html
	chromium --headless --disable-gpu --print-to-pdf=$@ \
	--no-pdf-header-footer $<

.PHONY: test dist
