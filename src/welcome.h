/*
 * Photeko - welcome screen: pick the kind of video before the editor opens.
 */
#ifndef __IMG_WELCOME_H__
#define __IMG_WELCOME_H__

#include "photeko.h"

enum { IMG_WELCOME_QUIT = 0, IMG_WELCOME_NEW = 1, IMG_WELCOME_OPEN = 2, IMG_WELCOME_RECOVERED = 3 };

/* Shows the screen (unless the user turned it off). Returns IMG_WELCOME_*.
 * IMG_WELCOME_NEW means the category and format of @img are already set. */
gint img_welcome_run( img_window_struct *img );

#endif
