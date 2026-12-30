#!/bin/bash

sudo apt install libusb-1.0-0-dev

echo 'SUBSYSTEM=="usb", ATTR{idVendor}=="5345", ATTR{idProduct}=="1234", MODE="0666", GROUP="plugdev", TAG+="uaccess"' | sudo tee /etc/udev/rules.d/60-owon-pds6062t.rules

sudo udevadm control --reload-rules && sudo udevadm trigger