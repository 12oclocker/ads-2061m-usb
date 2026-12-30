#!/bin/bash

echo " "
echo "Dump data from USB"
./owon_dump STARTBMP screen.bmp
./owon_dump STARTBIN wave.bin

echo " "
echo "Convert wave.bin to image"
./owon_plot wave.bin plot.bmp

echo " "
echo "Convert wave.bin to csv"
./owon_bin2csv wave.bin wave.csv
