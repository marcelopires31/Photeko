/*
 * Photeko - festive effects: falling snow, Christmas lights, confetti,
 * fireworks, golden sparkles and balloons. They are drawn over the slide
 * picture, under the template text, and are a pure function of time, so the
 * preview and the exported video look the same.
 */
#ifndef __IMG_FESTIVE_H__
#define __IMG_FESTIVE_H__

#include <gtk/gtk.h>
#include "photeko.h"

enum
{
	FESTIVE_NONE = 0,
	FESTIVE_SNOW,
	FESTIVE_LIGHTS,
	FESTIVE_CONFETTI,
	FESTIVE_FIREWORKS,
	FESTIVE_SPARKLES,
	FESTIVE_BALLOONS,
	FESTIVE_COUNT
};

const gchar *img_festive_name( gint kind );

/* Draws the effect of @slide. @t is the time in seconds since the still part
 * began and @total its length; with @t < 0 a still moment is drawn (editing). */
void img_festive_render( cairo_t *cr, gint w, gint h, const slide_struct *slide,
						 gdouble t, gdouble total );

GtkWidget *img_festive_panel_new( img_window_struct *img );
void       img_festive_ui_update( img_window_struct *img );

#endif
