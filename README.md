# parallel-final-project

Hayden R and Howard L

Running instructions: 

gcc -O2 -Wall -pthread -o maze-generator maze-generator.c
./maze-generator (width max of 200000) (height max of 200000) (seed max of 2^64) (# of threads) > maze.txt


gcc -O2 -Wall -pthread -o maze_bag maze_bag.c
./maze_bag x x x x > output file
