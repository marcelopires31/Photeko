/*
 *  Copyright (c) 2026 Photeko contributors
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 */

/* Direct editing in the preview: texts and logos are moved by dragging them
 * and resized by their corners, with snapping to the edges and the centre.
 *
 * While the editing view is drawn, everything that can be dragged tells
 * where it is (img_canvas_add). A press on one of them starts a drag; a
 * press anywhere else keeps the old behaviour (moving the picture). */

#ifndef PHOTEKO_CANVAS_H
#define PHOTEKO_CANVAS_H

#include "photeko.h"

typedef enum
{
	IMG_CANVAS_NONE = 0,
	IMG_CANVAS_TITLE,       /* a title layer: index = layer */
	IMG_CANVAS_SUBTITLE,    /* the text of the current slide */
	IMG_CANVAS_BRAND,       /* the logo of the brand kit */
	IMG_CANVAS_LOGO,        /* an extra logo: index = logo */
	IMG_CANVAS_MARK         /* corner mark of a clip caption: index = layer */
} ImgCanvasKind;

/* Drawing the editing view */
void     img_canvas_begin( gint w, gint h );
gboolean img_canvas_collecting( void );
void     img_canvas_add( ImgCanvasKind kind, gint index, gdouble x, gdouble y,
						 gdouble w, gdouble h, gboolean resizable );
void     img_canvas_end( cairo_t *cr );     /* draws the selection and guides */

/* The preview's drag gesture; TRUE when the canvas took the event */
gboolean img_canvas_press( img_window_struct *img, gdouble x, gdouble y );
gboolean img_canvas_motion( img_window_struct *img, gdouble dx, gdouble dy, GdkModifierType state );
gboolean img_canvas_release( img_window_struct *img );

/* Pointer shape over the preview */
void     img_canvas_hover( img_window_struct *img, gdouble x, gdouble y );

/* Selection (also set from the panels) */
void     img_canvas_select( ImgCanvasKind kind, gint index );
void     img_canvas_deselect( void );
gboolean img_canvas_selected( ImgCanvasKind *kind, gint *index );

/* Arrow keys move the selected item (Shift: 10 times more); Delete hides a logo */
gboolean img_canvas_key( img_window_struct *img, guint keyval, GdkModifierType state );

#endif
