/*
 * Photeko - video clips as slides.
 *
 * A clip is a slide like any other (transitions, templates, position in the
 * timeline), but while its still part runs, the frames come from the clip.
 * Frames are decoded by ffmpeg, one at a time, through a pipe.
 */
#ifndef __IMG_VIDEO_H__
#define __IMG_VIDEO_H__

#include <gtk/gtk.h>
#include "photeko.h"

/* Video models: how the clip is shown in the frame */
enum
{
	IMG_VMODEL_FULL = 0,   /* whole frame, project colour on the borders */
	IMG_VMODEL_CARD,       /* interview: rounded card on a dark stage */
	IMG_VMODEL_CINEMA,     /* warm colour and vignette */
	IMG_VMODEL_SOCIAL,     /* clip over a blurred copy of itself */
	IMG_VMODEL_COUNT
};

/* Asks for a clip and adds it to the end of the timeline */
gint img_video_add_files( img_window_struct *img, GSList *files );
void img_video_import( GtkMenuItem *item, img_window_struct *img );

/* Poster (first frame) of a clip, as a png in the cache folder. Caller frees. */
gchar *img_video_poster( const gchar *path, gdouble start );

/* Fills the clip fields of a slide. Returns FALSE if ffmpeg can't read the file. */
gboolean img_video_slide_setup( slide_struct *slide, const gchar *path );

/* Poster of the slide's current model (loading a project) */
gchar *img_video_poster_for_slide( slide_struct *slide );

/* Called by img_scale_image: recomposes clip posters according to their model */
void img_video_post_scale( const gchar *filename, cairo_surface_t *surface, const gdouble *bg );

/* Section of the side panel, shown only for clip slides */
extern GtkWidget *img_video_section;

/* Called for every still frame of a clip slide: reads the next frame of the clip
 * into img->image2 */
/* Starts decoding a clip ahead (during the transition into it) */
void img_video_draw_caption( cairo_t *cr, gint W, gint H, const slide_struct *s, gdouble t, gdouble end );
void img_video_draw_caption_part( cairo_t *cr, gint W, gint H, const slide_struct *s, gdouble t, gdouble end, gint part );
void img_video_preopen( img_window_struct *img, slide_struct *s, gdouble rate );
void img_video_next_frame( img_window_struct *img, gdouble rate );

/* Lower third and corner mark, @t seconds after the still part started */
void img_video_draw_overlays( cairo_t *cr, gint w, gint h, const slide_struct *slide, gdouble t );

/* Stops the decoder. Safe to call at any time. */
void img_video_close( void );

/* Sound of all clips, mixed and placed on the timeline, as a wav file.
 * Returns NULL when no clip has sound. @duck gets the ffmpeg filter that lowers
 * the music while a clip talks (caller frees). */
gchar *img_video_build_audio( img_window_struct *img, gchar **duck );

/* Side panel */
GtkWidget *img_video_panel_new( img_window_struct *img );
void       img_video_ui_update( img_window_struct *img );

/* Slide-start lookup used by the preview: TRUE if the slide plays a clip */
#define IMG_SLIDE_IS_VIDEO( s ) ( (s) && (s)->video_path )

const gchar *img_video_model_name( gint model );

gboolean img_video_split_at( img_window_struct *img, slide_struct *s, gdouble t );

/* Timeline trims of a clip (slip / roll); @poster rebuilds the thumbnail */
void img_video_set_trim( img_window_struct *img, slide_struct *s, gdouble start, gdouble dur, gboolean poster );

/* ---- clip effects: speed, freeze, repeat, reverse, boomerang ---------- */

/* Speed (1 = normal) and number of passes (repeats x 2 for a boomerang) */
gdouble  img_video_speed( const slide_struct *s );
gint     img_video_passes( const slide_struct *s );
/* TRUE if any effect is on */
gboolean img_video_has_fx( const slide_struct *s );
/* Seconds of the file that play (from video_start), worked out from the
 * slide's duration on the timeline */
gdouble  img_video_src_len( const slide_struct *s );
/* Length on the timeline when @src seconds of the file play */
gdouble  img_video_out_len( const slide_struct *s, gdouble src );
/* Longest the slide can be when the part starts @start seconds into the file */
gdouble  img_video_max_out( const slide_struct *s, gdouble start );
/* Start into the file after the slide's front edge moved by @dt seconds on the
 * timeline (front trims of roll, ripple and zones) */
gdouble  img_video_front_start( const slide_struct *s, gdouble start0, gdouble dt );
/* Short label for the timeline ("2×", "50% · reverse"...), NULL when none. Caller frees. */
gchar   *img_video_fx_label( const slide_struct *s );

/* Second of the file shown @local seconds into the still part, and that
 * frame as a picture with the clip's model (caller frees) */
gdouble  img_video_src_time( const slide_struct *s, gdouble local );
gchar   *img_video_frame_file( const slide_struct *s, gdouble local );

/* Reversed copies of clips (cached, made in the background). Export waits
 * for them; the preview plays forward until the copy is ready. */
void     img_video_rev_request( img_window_struct *img, slide_struct *s );
void     img_video_rev_prepare_all( img_window_struct *img );

#endif
