#!/bin/bash

gcc -O2 -Wall -Wextra owon_dump.c -o owon_dump $(pkg-config --cflags --libs libusb-1.0)
gcc -O2 -Wall -Wextra owon_bin2csv.c -o owon_bin2csv
gcc -O2 -Wall -Wextra owon_plot.c -lm -o owon_plot
