/*
 * Photeko - timeline: shows how long everything lasts and lets you change it.
 *
 * Lanes: slides (with their transitions), title, sound of video clips, music (3 rows).
 * Tools as in Kdenlive: Select, Range, Razor, Spacer, Ripple, Roll and Slip, with
 * snapping, markers, zone in/out (I/O), lift (Z), extract (Shift+X) and track
 * headers to mute or lock each row.
 * Drag the right edge of a slide to change its duration, drag the right edge
 * of a transition to change its speed, drag a slide to move it.
 */
#ifndef __IMG_TIMELINE_H__
#define __IMG_TIMELINE_H__

#include <gtk/gtk.h>
#include "photeko.h"

/* Adds the "Thumbnails | Timeline" switch and the timeline itself to @box,
 * around the existing thumbnail strip @thumbs. */
void img_timeline_attach( img_window_struct *img, GtkWidget *box, GtkWidget *thumbs );

/* Redraw soon (durations, order, selection or music changed) */
void img_timeline_refresh( void );

/* Time marked by clicking on the ruler (-1 = none) */
gdouble img_timeline_cursor( void );
gdouble img_timeline_now( void );                 /* playing position, or the marked time */
void img_timeline_park( gdouble t );              /* pause: mark @t */
void img_timeline_nudge( gdouble dt );            /* move the marked time */
void img_timeline_set_preview_clock( GtkWidget *label );
void img_timeline_set_preview_play( GtkWidget *button );
enum { IMG_ICON_START = 0, IMG_ICON_BACK, IMG_ICON_FWD };
GtkWidget *img_tl_icon_button_new( gint kind );   /* button with a drawn player symbol */

/* How many seconds into the still part of @slide the preview should start (0 = from its start) */
gdouble img_timeline_seek_for( img_window_struct *img, slide_struct *slide );

/* Hides or restores the whole bottom area (thumbnails / timeline) for full screen */
void img_timeline_set_fullscreen( gboolean fs );

/* Kdenlive-style tools: markers, mute and lock switches are kept in the project */
void img_timeline_reset( img_window_struct *img );
void img_timeline_set_divider( GtkWidget *paned );   /* preview / timeline divider */               /* new / closed project */
void img_timeline_save( img_window_struct *img, GKeyFile *kf );
void img_timeline_load( img_window_struct *img, GKeyFile *kf );

/* Marked zone (I/O or a stretch dragged on the ruler); FALSE when there is none */
gboolean img_timeline_zone( gdouble *a, gdouble *b );

#endif
