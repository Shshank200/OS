compile:	schedule.c
	gcc -Wall -o schedule schedule.c
run:	compile
	./schedule > out1.txt
vcompile:	schedule.c
	gcc -Wall -o schedule -DVERBOSE schedule.c
vrun:	vcompile
	./schedule > out.txt
db:	genproc.c
	gcc -Wall -o genproc genproc.c
clean:
	-rm -f genproc schedule proc.txt