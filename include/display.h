#ifndef DISPLAY_H
#define DISPLAY_H

#include "devices.h"
#include <stdio.h>

/* Prints one reading as "[HH:MM:SS] Device: ..." to out. */
void display_reading(FILE *out, const device_t *dev);

#endif