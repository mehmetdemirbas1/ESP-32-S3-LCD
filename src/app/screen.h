/*
 * A screen: something the UI task shows. start() sets up the display
 * layers once; frame() is then called once per display frame, right after
 * the scan-out has passed the sync line, and must finish well within a frame.
 */
#ifndef APP_SCREEN_H
#define APP_SCREEN_H

#include "port/board.h"
#include "port/status.h"

typedef struct {
    const char *name;
    status_t  (*start)(const board_t *board);
    void      (*frame)(void);
} app_screen_t;

#endif /* APP_SCREEN_H */
