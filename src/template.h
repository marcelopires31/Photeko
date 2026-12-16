/*
 * Photeko - slide templates (news post, quote, lower third, title card...).
 * A template draws a dark gradient or a colour overlay and up to four texts
 * (headline, caption, brand, credit), each with its own font, size and colour,
 * on top of the slide picture.
 */
#ifndef __IMG_TEMPLATE_H__
#define __IMG_TEMPLATE_H__

#include <gtk/gtk.h>
#include "photeko.h"

#define IMG_TEMPLATE_NONE 0

/* Number of templates, not counting "None" */
gint         img_template_count( void );
const gchar *img_template_name( gint id );

/* Fills empty text fields with examples and sets the template's default colour */
void img_template_apply_defaults( slide_struct *slide );

/* Draws the template of @slide on @cr, which covers a w x h frame */
void img_template_render( cairo_t *cr, gint w, gint h, const slide_struct *slide );

/* Position of the rolling credits: 0..1 while playing, -1 while editing */
void img_template_set_time( gdouble t, gdouble total );
void img_template_timing_refresh( img_window_struct *img );
void img_template_set_progress( gdouble p );

/* Same, faded by @alpha (0..1), used while a transition is running */
void img_template_render_alpha( cairo_t *cr, gint w, gint h,
								const slide_struct *slide, gdouble alpha );

/* TRUE while "Move the text by dragging" is on */
gboolean   img_template_drag_active( void );

/* ---- title layers ----------------------------------------------------------
 * A template is no longer tied to one slide: it is a layer on one of the two
 * title tracks of the timeline (T1, T2 on top), with its own start and length,
 * so it can begin at any moment, span transitions and several slides.
 * The lower third / corner mark of a video clip is a layer too. */
#define IMG_TPL_CLIP_CAPTION 1000   /* texts and frame come from ->clip */
#define IMG_TITLE_LANES      2

typedef struct
{
	slide_struct *s;       /* holds the template (tpl_* fields) */
	gdouble       start;   /* seconds from the start of the video */
	gdouble       dur;
	gint          lane;    /* 0 = T1, 1 = T2 (drawn on top) */
	slide_struct *clip;    /* clip whose lower third this is, or NULL */
} ImgLayer;

gint      img_layers_count( void );
ImgLayer *img_layer_nth( gint i );
gint      img_layer_add( img_window_struct *img, gint tpl_id, gdouble start, gdouble dur, gint lane );
gint      img_layer_split( img_window_struct *img, gint i, gdouble t );
gint      img_layer_duplicate( img_window_struct *img, gint i, gdouble start );
void      img_layer_remove( img_window_struct *img, gint i );
void      img_layers_clear( void );
void      img_layer_fit_lane( gint i );                 /* moves it to a free track if needed */
const gchar *img_layer_label( const ImgLayer *l );

gint      img_layer_selected( void );
void      img_layer_select( img_window_struct *img, gint i );
void      img_layer_select_for_slide( img_window_struct *img, slide_struct *slide );
slide_struct *img_template_target( img_window_struct *img );  /* what the panel edits */

/* Draws every layer visible at @t (animated, as in the video) */
void      img_layers_render( cairo_t *cr, gint w, gint h, gdouble t );
/* Editing view of the current slide (texts shown whole) */
void      img_layers_render_edit( img_window_struct *img, cairo_t *cr, gint w, gint h );

void      img_layers_save( img_window_struct *img, GKeyFile *kf );
void      img_layers_load( img_window_struct *img, GKeyFile *kf, gdouble time_offset, gint slide_offset );
void      img_layers_migrate( img_window_struct *img, gint slide_offset ); /* old projects */
gdouble   img_layers_time_end( img_window_struct *img );
void      img_layers_forget_slide( slide_struct *slide ); /* a clip is deleted */
void      img_layer_clip_caption_sync( img_window_struct *img, slide_struct *clip );

/* Side panel */
GtkWidget *img_template_panel_new( img_window_struct *img );
void       img_template_ui_update( img_window_struct *img );

#endif
