all:	cook waiter customer

cook:	cook.c common.h
	gcc -Wall -o cook cook.c

waiter:	waiter.c common.h
	gcc -Wall -o waiter waiter.c

customer:	customer.c common.h
	gcc -Wall -o customer customer.c

db:
	gcc -Wall -o gencustomers gencustomers.c
	./gencustomers > customers.txt

run_cook:	cook
	./cook > transcript_cook.txt

run_waiter:	waiter
	./waiter > transcript_waiter.txt

run_customer:	customer
	./customer > transcript_customer.txt

run:	cook waiter customer
	./cook > transcript_cook.txt &
	./waiter > transcript_waiter.txt &
	./customer > transcript_customer.txt

run1:	cook waiter customer
	(./cook & ./waiter & ./customer) > transcript_all.txt 2>&1


clean:
	rm -f cook waiter customer gencustomers
