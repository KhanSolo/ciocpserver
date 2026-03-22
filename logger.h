#ifndef LOGGER_H
#define LOGGER_H

#include <stdio.h>
#include <time.h>

void log_msg(const char* text) {
    if (!text) {
        fprintf(stderr, "Invalid log message\n");
        return;
    }
    time_t now = time(NULL);
    printf("[%s] %s\n", ctime(&now), text);
}

#endif // LOGGER_H