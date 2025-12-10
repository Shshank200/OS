run:    demandpaging.cpp
	g++ -Wall -o runsearch demandpaging.cpp
	./runsearch > out.txt

vrun:   demandpaging.cpp
	g++ -Wall -DVERBOSE -o runsearch demandpaging.cpp
	./runsearch > out1.txt

db: gensearch.c
	gcc -Wall -o gensearch gensearch.c
	./gensearch
	
clean:
	-rm -f runsearch gensearch