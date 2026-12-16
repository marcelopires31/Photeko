/*
 *  Copyright (c) 2026 Photeko contributors
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 */

/* Logos of the project: as many as wanted, each an image placed anywhere on
 * the frame (moved and resized in the preview), with its own opacity and,
 * if wanted, a time window. The brand kit logo is drawn by brand.c and can
 * also be moved in the preview. Saved in the project ("[logo N]"). */

#ifndef PHOTEKO_LOGOS_H
#define PHOTEKO_LOGOS_H

#include "photeko.h"

gint     img_logos_count( void );
void     img_logo_add( img_window_struct *img, const gchar *path );
void     img_logo_remove( img_window_struct *img, gint i );
void     img_logos_clear( void );

/* Rectangle of logo @i on a frame of @W x @H: top-left corner and width
 * (the height follows the picture) */
void     img_logo_set_rect( gint i, gdouble W, gdouble H, gdouble x, gdouble y, gdouble w );

/* Draws the brand logo and every logo shown at @t seconds (@t < 0: the
 * editing view, all of them) */
void     img_logos_draw( cairo_t *cr, gint w, gint h, gdouble t );

void     img_logos_save( GKeyFile *kf );
void     img_logos_load( GKeyFile *kf );

/* The list in the Effects tab */
GtkWidget *img_logos_panel_new( img_window_struct *img );
void     img_logos_panel_refresh( void );
void     img_logos_panel_select( gint i );

#endif
