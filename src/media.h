/*
 *  Copyright (c) 2026 Photeko contributors
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 */

/* Media panel: the photos, videos and music of the project, kept apart from
 * the timeline (like the Kdenlive project bin). Items are dragged from it to
 * the timeline: pictures and videos to V1, music to A2-A4. */

#ifndef PHOTEKO_MEDIA_H
#define PHOTEKO_MEDIA_H

#include "photeko.h"

enum { MEDIA_NONE = 0, MEDIA_IMAGE, MEDIA_VIDEO, MEDIA_AUDIO };

GtkWidget *img_media_panel( img_window_struct *img );
gint       img_media_kind( const gchar *path );
void       img_media_add( img_window_struct *img, const gchar *path );
void       img_media_clear( void );
void       img_media_save( GKeyFile *kf );
void       img_media_load( img_window_struct *img, GKeyFile *kf );
void       img_media_sync( img_window_struct *img );   /* adds the files used by the project */

/* Puts @files (paths, freed) on the timeline: pictures and videos become slides
 * before slide @slide_index (-1 = at the end); music goes to music row @lane
 * (0..2, -1 = first free) starting at @t seconds (-1 = automatic). */
void       img_media_place( img_window_struct *img, GSList *files,
							gint slide_index, gint lane, gdouble t );

#endif
