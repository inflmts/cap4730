model: main.c
	gcc -Wall -o $@ $< -lglfw -lGLEW -lGL -lm

test: model
	./model cow.obj

test2: model
	./model cow.obj flowers.obj

dist: hw3.tar.gz

hw3.tar.gz: \
	README Makefile report.pdf \
	main.c vertex.glsl fragment.glsl \
	cow.obj flowers.obj
	tar -czf $@ $^

report.pdf: report.html image1.png image2.png image3.png image4.png
	chromium --headless --disable-gpu --print-to-pdf=$@ \
	--no-pdf-header-footer $<

.PHONY: test test2 dist
