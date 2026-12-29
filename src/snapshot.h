/* Photeko - saves slides as pictures (PNG / JPEG), for posts and covers */
#ifndef __IMG_SNAPSHOT_H__
#define __IMG_SNAPSHOT_H__
#include <gtk/gtk.h>
#include "photeko.h"
void img_save_images( GtkWidget *button, img_window_struct *img );
/* The frame at the marked time of the timeline, as the video's cover */
void img_save_cover( GtkWidget *button, img_window_struct *img );
#endif
