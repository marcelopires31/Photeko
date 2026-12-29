/*
 * Photeko - music tracks on the timeline (offset, fades, waveform)
 */
#ifndef PHOTEKO_MUSICMIX_H
#define PHOTEKO_MUSICMIX_H

#include <gtk/gtk.h>
#include "photeko.h"

/* liststore columns added after the original six */
#define MUS_COL_MANUAL 6   /* gboolean: start placed by hand */
#define MUS_COL_START  7   /* double: start on the timeline, s */
#define MUS_COL_FIN    8   /* double: fade in, s */
#define MUS_COL_FOUT   9   /* double: fade out, s */
#define MUS_COL_IN     10  /* double: where in the file the track starts (cut), s */
#define MUS_COL_LEN    11  /* double: how much of the file is used, 0 = until the end */

#define MUS_COL_VOL    12  /* double: volume change, dB */
#define MUS_COL_NORM   13  /* gboolean: normalise loudness */
#define MUS_COL_FX     14  /* int: bit mask of FX_* */
#define MUS_COL_LANE   15  /* int: timeline row A2.. as 1.., 0 = automatic (first free row) */

#define FX_BASS   1   /* bass boost */
#define FX_TREBLE 2   /* treble boost */
#define FX_VOICE  4   /* clean voice: removes rumble and hiss */
#define FX_ECHO   8
#define FX_COMP   16  /* evens out loud and soft parts */
#define FX_MUTE   32

struct _GString;
void img_audio_fx_filters( GString *fc, gint fx, gboolean norm );

typedef struct
{
	gchar   *path;      /* full path */
	gchar   *name;
	gint     secs;      /* length of the whole file */
	gdouble  in;        /* cut: start inside the file */
	gdouble  dur;       /* length on the timeline */
	gboolean manual;
	gdouble  start;     /* resolved start on the timeline */
	gdouble  fin, fout;
	gdouble  vol;       /* dB */
	gboolean norm;
	gint     fx;
	gint     lane_pin;  /* MUS_COL_LANE: 0 automatic, n = row n-1 */
} MusicTrack;

#define MUSIC_LANES 3   /* A2, A3, A4 */

GArray  *img_music_tracks( img_window_struct *img );
void     img_music_lanes( GArray *tracks, gint *lane );   /* lane (0..MUSIC_LANES-1) of each track */
void     img_music_tracks_free( GArray *a );
gdouble  img_music_end( img_window_struct *img );
gboolean img_music_is_custom( img_window_struct *img );
void     img_music_set_track( img_window_struct *img, gint index, gboolean manual,
							  gdouble start, gdouble fin, gdouble fout );
gchar   *img_music_build_mix( img_window_struct *img, gdouble total );
void     img_music_set_cut( img_window_struct *img, gint index, gdouble in, gdouble len );
gboolean img_music_split( img_window_struct *img, gint index, gdouble at );   /* at: s from the start of the track */
void     img_music_set_fx( img_window_struct *img, gint index, gdouble vol_db, gboolean norm, gint fx );
void     img_music_set_lane( img_window_struct *img, gint index, gint lane );   /* -1 = automatic */
void     img_music_remove( img_window_struct *img, gint index );
gdouble  img_slide_start_time( img_window_struct *img, slide_struct *s );     /* start of its transition */

/* normalised peaks, 10 per second; NULL while still being computed */
const gfloat *img_music_peaks( const gchar *path, gint *n );

/* Same length for every photo so the video ends with the music (menu and Audio tab) */
void img_fit_photos_to_music( GtkWidget *w, img_window_struct *img );

#endif
