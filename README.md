# parallel-final-project

Hayden R and Howard L

Running instructions: 

gcc -O2 -Wall -pthread -o maze-generator maze-generator.c
./maze-generator (width max of 200000) (height max of 200000) (seed max of 2^64) (# of threads) > maze.txt


gcc -O2 -Wall -pthread -o maze-bag maze-bag.c
./maze-bag 5 20 10 123 4 > maze-bag-output.txt

Arguments: number of mazes, width, height, seed, and number of threads.

Any argument can be replaced with `-` to pick it at random:
- number of mazes: 1-10
- width / height: 5-50
- seed: any 64-bit value
- threads: 1 up to the number of CPU cores

For example, `./maze-bag - - - - -` randomizes everything, and `./maze-bag 3 - - 123 4` makes 3 mazes of random size from seed 123. The first line of the output shows the values that were chosen.
