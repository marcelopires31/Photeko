/*
 * Photeko - automatic background blur ("portrait mode").
 *
 * The work is done by photeko-blur.py (people segmentation with onnxruntime).
 * It writes a new picture in the cache folder and the slide uses it instead
 * of the original; the original is kept to undo.
 */
#ifndef __IMG_BLUR_H__
#define __IMG_BLUR_H__

#include <gtk/gtk.h>
#include "photeko.h"

GtkWidget *img_blur_panel_new( img_window_struct *img );
void       img_blur_ui_update( img_window_struct *img );

/* Section of the side panel (shown for picture slides) */
extern GtkWidget *img_blur_section;

/* Loading a project: applies the saved blur, waiting for it (cache is used when present) */
void img_blur_restore( slide_struct *slide, gint level );

/* Back to the picture without blur (before rotating, for instance) */
void img_blur_undo( slide_struct *slide );

#endif
