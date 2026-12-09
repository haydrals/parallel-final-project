# parallel-final-project

Hayden R and Howard L

Running instructions: 

gcc -O2 -Wall -pthread -o maze-generator maze-generator.c
./maze-generator (width max of 200000) (height max of 200000) (seed max of 2^64) (# of threads) > maze.txt


gcc -O2 -Wall -pthread -o maze-bag maze-bag.c
./maze-bag 5 20 10 123 4 > maze-bag-output.txt

Arguments: number of mazes, width, height, seed (or `-` for a random seed), and number of threads.
