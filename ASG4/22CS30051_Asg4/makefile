all:	boardgen.c block.cpp coordinator.cpp
	g++ -o block block.cpp
	g++ -o coordinator coordinator.cpp
run:	all
	./coordinator
clean:
	-rm -f block coordinator