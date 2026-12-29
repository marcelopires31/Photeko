/*
 * Photeko - music tracks on the timeline (offset, fades, waveform)
 */
#include <string.h>
#include <math.h>
#include <unistd.h>
#include <glib/gi18n.h>
#include "musicmix.h"
#include "support.h"
#include "timeline.h"
#include "callbacks.h"
#include "template.h"

/* Timeline row (A2, A3, A4) of each track. A track placed on a row by the
 * timeline keeps it; the others take the first row that is free at their
 * time. Overlapping tracks never share a row. */
static gboolean
lane_free( GArray *busy, gint lane, gdouble a, gdouble b )
{
	guint i;

	for( i = 0; i < busy->len; i += 3 )
	{
		gdouble l = g_array_index( busy, gdouble, i ), s = g_array_index( busy, gdouble, i + 1 ), e = g_array_index( busy, gdouble, i + 2 );
		if( (gint)l == lane && a < e - 0.001 && b > s + 0.001 )
			return( FALSE );
	}
	return( TRUE );
}

void
img_music_lanes( GArray *tr, gint *lane )
{
	gint    n = (gint)tr->len, i, j, k, pass;
	gint   *order = g_new( gint, MAX( 1, n ) );
	GArray *busy = g_array_new( FALSE, FALSE, sizeof( gdouble ) );

	for( i = 0; i < n; i++ )
		order[i] = i;
	for( i = 1; i < n; i++ )
		for( j = i; j > 0 && g_array_index( tr, MusicTrack, order[j] ).start < g_array_index( tr, MusicTrack, order[j - 1] ).start; j-- )
		{
			gint t = order[j]; order[j] = order[j - 1]; order[j - 1] = t;
		}
	/* pinned tracks first, then the automatic ones */
	for( pass = 0; pass < 2; pass++ )
		for( i = 0; i < n; i++ )
		{
			MusicTrack *t = &g_array_index( tr, MusicTrack, order[i] );
			gint want = t->lane_pin > 0 ? MIN( t->lane_pin - 1, MUSIC_LANES - 1 ) : 0;
			gint best = -1;
			gdouble v;

			if( ( pass == 0 ) != ( t->lane_pin > 0 ) )
				continue;
			for( k = 0; k < MUSIC_LANES && best < 0; k++ )
			{
				gint ln = ( want + k ) % MUSIC_LANES;
				if( lane_free( busy, ln, t->start, t->start + t->dur ) )
					best = ln;
			}
			if( best < 0 )
				best = MUSIC_LANES - 1;
			lane[order[i]] = best;
			v = best; g_array_append_val( busy, v );
			v = t->start; g_array_append_val( busy, v );
			v = t->start + t->dur; g_array_append_val( busy, v );
		}
	g_array_free( busy, TRUE );
	g_free( order );
}

void
img_music_set_lane( img_window_struct *img, gint index, gint lane )
{
	GtkTreeIter it;

	if( gtk_tree_model_iter_nth_child( GTK_TREE_MODEL( img->music_file_liststore ), &it, NULL, index ) )
	{
		gtk_list_store_set( img->music_file_liststore, &it, MUS_COL_LANE, lane < 0 ? 0 : lane + 1, -1 );
		img_taint_project( img );
		img_timeline_refresh();
	}
}

GArray *
img_music_tracks( img_window_struct *img )
{
	GArray       *a = g_array_new( FALSE, TRUE, sizeof( MusicTrack ) );
	GtkTreeModel *m = GTK_TREE_MODEL( img->music_file_liststore );
	GtkTreeIter   it;
	gdouble       at = 0;

	if( gtk_tree_model_get_iter_first( m, &it ) )
		do
		{
			MusicTrack t;
			gchar *dir = NULL, *file = NULL;
			gboolean manual = FALSE;
			gint secs = 0;

			memset( &t, 0, sizeof( t ) );
			gdouble len = 0;

			gtk_tree_model_get( m, &it, 0, &dir, 1, &file, 3, &secs,
								MUS_COL_MANUAL, &manual, MUS_COL_START, &t.start,
								MUS_COL_FIN, &t.fin, MUS_COL_FOUT, &t.fout,
								MUS_COL_IN, &t.in, MUS_COL_LEN, &len,
								MUS_COL_VOL, &t.vol, MUS_COL_NORM, &t.norm, MUS_COL_FX, &t.fx,
								MUS_COL_LANE, &t.lane_pin, -1 );
			t.dur = len > 0 ? MIN( len, MAX( 0.5, secs - t.in ) ) : MAX( 0.5, secs - t.in );
			t.path = g_build_filename( dir, file, NULL );
			t.name = file;
			t.secs = secs;
			t.manual = manual;
			if( ! manual )
				t.start = at;
			at = t.start + t.dur;
			g_free( dir );
			g_array_append_val( a, t );
		}
		while( gtk_tree_model_iter_next( m, &it ) );
	return( a );
}

void
img_music_tracks_free( GArray *a )
{
	guint i;

	for( i = 0; i < a->len; i++ )
	{
		MusicTrack *t = &g_array_index( a, MusicTrack, i );
		g_free( t->path );
		g_free( t->name );
	}
	g_array_free( a, TRUE );
}

gdouble
img_music_end( img_window_struct *img )
{
	GArray *a = img_music_tracks( img );
	gdouble end = 0;
	guint i;

	for( i = 0; i < a->len; i++ )
	{
		MusicTrack *t = &g_array_index( a, MusicTrack, i );
		end = MAX( end, t->start + t->dur );
	}
	img_music_tracks_free( a );
	return( end );
}

gboolean
img_music_is_custom( img_window_struct *img )
{
	GArray *a = img_music_tracks( img );
	gboolean c = FALSE;
	guint i;

	for( i = 0; i < a->len; i++ )
	{
		MusicTrack *t = &g_array_index( a, MusicTrack, i );
		if( t->manual || t->fin > 0.01 || t->fout > 0.01 || t->in > 0.01 || t->dur < t->secs - 0.05 ||
			fabs( t->vol ) > 0.05 || t->norm || t->fx )
			c = TRUE;
	}
	img_music_tracks_free( a );
	return( c );
}

void
img_music_set_fx( img_window_struct *img, gint index, gdouble vol_db, gboolean norm, gint fx )
{
	GtkTreeIter it;

	if( gtk_tree_model_iter_nth_child( GTK_TREE_MODEL( img->music_file_liststore ), &it, NULL, index ) )
	{
		gtk_list_store_set( img->music_file_liststore, &it, MUS_COL_VOL, vol_db,
							MUS_COL_NORM, norm, MUS_COL_FX, fx, -1 );
		img_taint_project( img );
		img_timeline_refresh();
	}
}

void
img_music_set_track( img_window_struct *img, gint index, gboolean manual,
					 gdouble start, gdouble fin, gdouble fout )
{
	GtkTreeIter it;

	if( gtk_tree_model_iter_nth_child( GTK_TREE_MODEL( img->music_file_liststore ), &it, NULL, index ) )
	{
		gtk_list_store_set( img->music_file_liststore, &it, MUS_COL_MANUAL, manual,
							MUS_COL_START, start, MUS_COL_FIN, fin, MUS_COL_FOUT, fout, -1 );
		img_taint_project( img );
		img_timeline_refresh();
	}
}

/* Seconds of the fade put on a cut that has no fade of its own */
#define CUT_FADE 0.012

/* Mixes all the tracks, with their offsets and fades, into one wav. */
gchar *
img_music_build_mix( img_window_struct *img, gdouble total )
{
	GArray  *a = img_music_tracks( img );
	GPtrArray *argv = g_ptr_array_new_with_free_func( g_free );
	GString *fc = g_string_new( NULL );
	gchar   *out = g_strdup_printf( "%s/photeko_music_mix_%d.wav", g_get_tmp_dir(), (int)getpid() );
	gint     status = 0;
	gboolean ok;
	guint    i;
	gdouble  fo = MIN( (gdouble)img->audio_fadeout, MAX( total, 0.1 ) );
	gint    *lanes = NULL;

	if( a->len == 0 )
	{
		img_music_tracks_free( a );
		g_ptr_array_free( argv, TRUE );
		g_string_free( fc, TRUE );
		g_free( out );
		return( NULL );
	}
	g_ptr_array_add( argv, g_strdup( "ffmpeg" ) );
	g_ptr_array_add( argv, g_strdup( "-v" ) );
	g_ptr_array_add( argv, g_strdup( "error" ) );
	g_ptr_array_add( argv, g_strdup( "-y" ) );
	lanes = g_new0( gint, a->len );
	img_music_lanes( a, lanes );
	for( i = 0; i < a->len; i++ )
	{
		MusicTrack *t = &g_array_index( a, MusicTrack, i );
		gint ms = (gint)( t->start * 1000 + 0.5 );
		gboolean lane_muted = ( img->tl_mute_lanes & ( 1 << lanes[i] ) ) != 0;
		gchar b1[G_ASCII_DTOSTR_BUF_SIZE], b2[G_ASCII_DTOSTR_BUF_SIZE], b3[G_ASCII_DTOSTR_BUF_SIZE];

		g_ptr_array_add( argv, g_strdup( "-i" ) );
		g_ptr_array_add( argv, g_strdup( t->path ) );
		g_string_append_printf( fc, "[%u:a]atrim=start=%s:duration=%s,asetpts=PTS-STARTPTS,aresample=44100,aformat=sample_fmts=fltp:channel_layouts=stereo",
								i, g_ascii_dtostr( b1, sizeof b1, t->in ), g_ascii_dtostr( b2, sizeof b2, t->dur ) );
		if( t->fx & FX_VOICE )
			g_string_append( fc, ",highpass=f=80,afftdn=nf=-25" );
		if( t->fx & FX_BASS )
			g_string_append( fc, ",bass=g=8" );
		if( t->fx & FX_TREBLE )
			g_string_append( fc, ",treble=g=6" );
		if( t->fx & FX_COMP )
			g_string_append( fc, ",acompressor=threshold=-20dB:ratio=3:attack=20:release=250:makeup=3" );
		if( t->fx & FX_ECHO )
			g_string_append( fc, ",aecho=0.8:0.88:60:0.4" );
		if( t->norm )
			g_string_append( fc, ",loudnorm=I=-16:TP=-1.5:LRA=11,aresample=44100,aformat=sample_fmts=fltp:channel_layouts=stereo" );
		if( ( t->fx & FX_MUTE ) || lane_muted )
			g_string_append( fc, ",volume=0" );
		else if( fabs( t->vol ) > 0.05 )
		{
			gchar bv[G_ASCII_DTOSTR_BUF_SIZE];
			g_string_append_printf( fc, ",volume=%sdB", g_ascii_dtostr( bv, sizeof bv, t->vol ) );
		}
		if( t->fin > 0.01 )
			g_string_append_printf( fc, ",afade=t=in:st=0:d=%s", g_ascii_dtostr( b1, sizeof b1, t->fin ) );
		else if( t->in > 0.05 )
			/* a part cut inside the song: a tiny fade so the cut does not click */
			g_string_append_printf( fc, ",afade=t=in:st=0:d=%s", g_ascii_dtostr( b1, sizeof b1, CUT_FADE ) );
		if( t->fout > 0.01 )
			g_string_append_printf( fc, ",afade=t=out:st=%s:d=%s",
									g_ascii_dtostr( b2, sizeof b2, MAX( 0, t->dur - t->fout ) ),
									g_ascii_dtostr( b3, sizeof b3, t->fout ) );
		else if( t->in + t->dur < t->secs - 0.05 )
			g_string_append_printf( fc, ",afade=t=out:st=%s:d=%s",
									g_ascii_dtostr( b2, sizeof b2, MAX( 0, t->dur - CUT_FADE ) ),
									g_ascii_dtostr( b3, sizeof b3, CUT_FADE ) );
		g_string_append_printf( fc, ",adelay=%d|%d[a%u];", ms, ms, i );
	}
	for( i = 0; i < a->len; i++ )
		g_string_append_printf( fc, "[a%u]", i );
	{
		gchar b1[G_ASCII_DTOSTR_BUF_SIZE], b2[G_ASCII_DTOSTR_BUF_SIZE], b3[G_ASCII_DTOSTR_BUF_SIZE];
		g_string_append_printf( fc, "amix=inputs=%u:normalize=0:duration=longest", a->len );
		if( total > 0.5 )
			g_string_append_printf( fc, ",apad=whole_dur=%s", g_ascii_dtostr( b1, sizeof b1, total ) );
		if( fo > 0.01 && total > 0.5 )
			g_string_append_printf( fc, ",afade=t=out:st=%s:d=%s",
									g_ascii_dtostr( b2, sizeof b2, MAX( 0, total - fo ) ),
									g_ascii_dtostr( b3, sizeof b3, fo ) );
		g_string_append( fc, "[m]" );
	}
	if( g_getenv( "PHOTEKO_DEBUG" ) ) g_printerr( "MIXFC total=%f %s\n", total, fc->str );
	g_ptr_array_add( argv, g_strdup( "-filter_complex" ) );
	g_ptr_array_add( argv, g_strdup( fc->str ) );
	g_ptr_array_add( argv, g_strdup( "-map" ) );
	g_ptr_array_add( argv, g_strdup( "[m]" ) );
	if( total > 0.5 )
	{
		gchar bt[G_ASCII_DTOSTR_BUF_SIZE];
		g_ptr_array_add( argv, g_strdup( "-t" ) );
		g_ptr_array_add( argv, g_strdup( g_ascii_dtostr( bt, sizeof bt, total ) ) );
	}
	g_ptr_array_add( argv, g_strdup( "-ar" ) );
	g_ptr_array_add( argv, g_strdup( "44100" ) );
	g_ptr_array_add( argv, g_strdup( "-ac" ) );
	g_ptr_array_add( argv, g_strdup( "2" ) );
	g_ptr_array_add( argv, g_strdup( out ) );
	g_ptr_array_add( argv, NULL );

	ok = img_audio_job( (gchar **)argv->pdata, out, NULL );
	(void)status;
	if( ! ok || ( ! img_audio_jobs_deferring() && ! g_file_test( out, G_FILE_TEST_EXISTS ) ) )
	{
		g_free( out );
		out = NULL;
	}
	img_music_tracks_free( a );
	g_free( lanes );
	g_ptr_array_free( argv, TRUE );
	g_string_free( fc, TRUE );
	return( out );
}

/* ---- waveform ------------------------------------------------------------- */

typedef struct { gfloat *v; gint n; gboolean pending; } Peaks;
static GHashTable *peak_cache = NULL;

typedef struct { gchar *path; gfloat *v; gint n; } PeakJob;

static gboolean
peaks_done( gpointer d )
{
	PeakJob *j = d;
	Peaks *p = g_hash_table_lookup( peak_cache, j->path );

	if( p )
	{
		p->v = j->v;
		p->n = j->n;
		p->pending = FALSE;
	}
	else
		g_free( j->v );
	g_free( j->path );
	g_free( j );
	img_timeline_refresh();
	return( G_SOURCE_REMOVE );
}

static gpointer
peaks_thread( gpointer d )
{
	PeakJob *j = d;
	gchar *argv[] = { "ffmpeg", "-v", "quiet", "-i", j->path, "-vn", "-ac", "1", "-ar", "2000",
					  "-f", "s16le", "-", NULL };
	gint fd = -1;
	GPid pid;
	GArray *pk = g_array_new( FALSE, FALSE, sizeof( gfloat ) );
	gint16 buf[4096];
	gint   cnt = 0;
	gfloat mx = 0, cur = 0;
	gssize r;
	gint   have = 0;
	gchar *raw = (gchar *)buf;

	if( g_spawn_async_with_pipes( NULL, argv, NULL, G_SPAWN_SEARCH_PATH | G_SPAWN_DO_NOT_REAP_CHILD |
								  G_SPAWN_STDERR_TO_DEV_NULL, NULL, NULL, &pid, NULL, &fd, NULL, NULL ) )
	{
		while( ( r = read( fd, raw + have, sizeof( buf ) - have ) ) > 0 )
		{
			gint ns, k;

			have += (gint)r;
			ns = have / 2;
			for( k = 0; k < ns; k++ )
			{
				gfloat a = fabsf( (gfloat)buf[k] );
				if( a > cur ) cur = a;
				if( ++cnt == 200 )
				{
					g_array_append_val( pk, cur );
					if( cur > mx ) mx = cur;
					cur = 0; cnt = 0;
				}
			}
			have -= ns * 2;
			if( have ) raw[0] = raw[ns * 2];
			if( pk->len > 36000 ) break;
		}
		close( fd );
		g_spawn_close_pid( pid );
	}
	if( mx > 0 )
	{
		guint i;
		for( i = 0; i < pk->len; i++ )
			g_array_index( pk, gfloat, i ) /= mx;
	}
	j->n = (gint)pk->len;
	j->v = (gfloat *)g_array_free( pk, FALSE );
	g_idle_add( peaks_done, j );
	return( NULL );
}

const gfloat *
img_music_peaks( const gchar *path, gint *n )
{
	Peaks *p;

	if( ! peak_cache )
		peak_cache = g_hash_table_new_full( g_str_hash, g_str_equal, g_free, NULL );
	p = g_hash_table_lookup( peak_cache, path );
	if( ! p )
	{
		PeakJob *j = g_new0( PeakJob, 1 );

		p = g_new0( Peaks, 1 );
		p->pending = TRUE;
		g_hash_table_insert( peak_cache, g_strdup( path ), p );
		j->path = g_strdup( path );
		g_thread_unref( g_thread_new( "peaks", peaks_thread, j ) );
	}
	if( p->pending || p->n <= 0 )
		return( NULL );
	*n = p->n;
	return( p->v );
}

/* ---- cutting ---------------------------------------------------------------- */

void
img_music_set_cut( img_window_struct *img, gint index, gdouble in, gdouble len )
{
	GtkTreeIter it;

	if( gtk_tree_model_iter_nth_child( GTK_TREE_MODEL( img->music_file_liststore ), &it, NULL, index ) )
	{
		gtk_list_store_set( img->music_file_liststore, &it, MUS_COL_IN, in, MUS_COL_LEN, len, -1 );
		img_taint_project( img );
		img_timeline_refresh();
	}
}

/* Cuts the track in two at @at seconds from its start. The second part stays where it was. */
gboolean
img_music_split( img_window_struct *img, gint index, gdouble at )
{
	GArray       *a = img_music_tracks( img );
	GtkTreeIter   it, nit;
	MusicTrack   *t;
	gchar        *p0 = NULL, *p1 = NULL, *p2 = NULL, *p4 = NULL, *p5 = NULL;
	gint          p3 = 0;
	gboolean      ok = FALSE;
	guint         i;

	if( index < 0 || index >= (gint)a->len )
	{
		img_music_tracks_free( a );
		return( FALSE );
	}
	t = &g_array_index( a, MusicTrack, index );
	if( at < 0.3 || t->dur - at < 0.3 ||
		! gtk_tree_model_iter_nth_child( GTK_TREE_MODEL( img->music_file_liststore ), &it, NULL, index ) )
	{
		img_music_tracks_free( a );
		return( FALSE );
	}
	/* the tracks after this one stay where they are */
	for( i = index + 1; i < a->len; i++ )
	{
		MusicTrack *o = &g_array_index( a, MusicTrack, i );
		GtkTreeIter oi;

		if( ! o->manual && gtk_tree_model_iter_nth_child( GTK_TREE_MODEL( img->music_file_liststore ), &oi, NULL, i ) )
			gtk_list_store_set( img->music_file_liststore, &oi, MUS_COL_MANUAL, TRUE, MUS_COL_START, o->start, -1 );
	}
	gtk_tree_model_get( GTK_TREE_MODEL( img->music_file_liststore ), &it, 0, &p0, 1, &p1, 2, &p2, 3, &p3, 4, &p4, 5, &p5, -1 );
	gtk_list_store_insert_after( img->music_file_liststore, &nit, &it );
	gtk_list_store_set( img->music_file_liststore, &nit, 0, p0, 1, p1, 2, p2, 3, p3, 4, p4, 5, p5,
						MUS_COL_MANUAL, TRUE, MUS_COL_START, t->start + at,
						MUS_COL_FIN, 0.0, MUS_COL_FOUT, t->fout,
						MUS_COL_IN, t->in + at, MUS_COL_LEN, t->dur - at,
						MUS_COL_VOL, t->vol, MUS_COL_NORM, t->norm, MUS_COL_FX, t->fx,
						MUS_COL_LANE, t->lane_pin, -1 );
	gtk_list_store_set( img->music_file_liststore, &it, MUS_COL_MANUAL, TRUE, MUS_COL_START, t->start,
						MUS_COL_FOUT, 0.0, MUS_COL_LEN, at, -1 );
	g_free( p0 ); g_free( p1 ); g_free( p2 ); g_free( p4 ); g_free( p5 );
	ok = TRUE;
	img_music_tracks_free( a );
	img_taint_project( img );
	img_timeline_refresh();
	return( ok );
}

/* Deletes a track; the ones after it stay where they are. */
void
img_music_remove( img_window_struct *img, gint index )
{
	GArray     *a = img_music_tracks( img );
	GtkTreeIter it;
	guint       i;

	if( index < 0 || index >= (gint)a->len )
	{
		img_music_tracks_free( a );
		return;
	}
	for( i = index + 1; i < a->len; i++ )
	{
		MusicTrack *o = &g_array_index( a, MusicTrack, i );
		GtkTreeIter oi;

		if( ! o->manual && gtk_tree_model_iter_nth_child( GTK_TREE_MODEL( img->music_file_liststore ), &oi, NULL, i ) )
			gtk_list_store_set( img->music_file_liststore, &oi, MUS_COL_MANUAL, TRUE, MUS_COL_START, o->start, -1 );
	}
	if( gtk_tree_model_iter_nth_child( GTK_TREE_MODEL( img->music_file_liststore ), &it, NULL, index ) )
		gtk_list_store_remove( img->music_file_liststore, &it );
	img_music_tracks_free( a );
	img_taint_project( img );
	img_timeline_refresh();
}

/* Time at which the transition into slide @s starts. */
gdouble
img_slide_start_time( img_window_struct *img, slide_struct *s )
{
	GtkTreeModel *m = GTK_TREE_MODEL( img->thumbnail_model );
	GtkTreeIter   it;
	gdouble       off = 0;

	if( gtk_tree_model_get_iter_first( m, &it ) )
		do
		{
			slide_struct *c = NULL;

			gtk_tree_model_get( m, &it, 1, &c, -1 );
			if( c == s )
				return( off );
			off += ( c->render ? c->speed : 0 ) + c->duration;
		}
		while( gtk_tree_model_iter_next( m, &it ) );
	return( 0 );
}

/* Appends the effect filters of a track (not volume, mute or fades) */
void
img_audio_fx_filters( GString *fc, gint fx, gboolean norm )
{
	if( fx & FX_VOICE )
		g_string_append( fc, ",highpass=f=80,afftdn=nf=-25" );
	if( fx & FX_BASS )
		g_string_append( fc, ",bass=g=8" );
	if( fx & FX_TREBLE )
		g_string_append( fc, ",treble=g=6" );
	if( fx & FX_COMP )
		g_string_append( fc, ",acompressor=threshold=-20dB:ratio=3:attack=20:release=250:makeup=3" );
	if( fx & FX_ECHO )
		g_string_append( fc, ",aecho=0.8:0.88:60:0.4" );
	if( norm )
		g_string_append( fc, ",loudnorm=I=-16:TP=-1.5:LRA=11,aresample=48000,aformat=channel_layouts=stereo" );
}

/* ---- fit the photos to the music ------------------------------------------ */

/* Gives every photo (not the clips) the same length so the video ends with the
 * last song. Titles keep their place relative to the slide they are on. */
void
img_fit_photos_to_music( GtkWidget *w, img_window_struct *img )
{
	GtkTreeModel *model = GTK_TREE_MODEL( img->thumbnail_model );
	GtkTreeIter   it;
	GArray       *slides = g_array_new( FALSE, FALSE, sizeof( slide_struct * ) );
	gdouble       music = img_music_end( img ), fixed = 0, d, *a0, *b0, *a1, *b1;
	gint          photos = 0, motion = 0;
	guint         i;
	gchar        *msg;

	(void)w;
	if( music < 0.5 )
	{
		img_message( img, TRUE, _("There is no music yet: add a song first (Add music).\n") );
		img_set_statusbar_message( img, 0 );
		g_array_free( slides, TRUE );
		return;
	}
	if( gtk_tree_model_get_iter_first( model, &it ) )
		do
		{
			slide_struct *s;

			gtk_tree_model_get( model, &it, 1, &s, -1 );
			g_array_append_val( slides, s );
			if( s->render )
				fixed += s->speed;
			if( s->video_path )
				fixed += s->duration;
			else
			{
				photos++;
				if( s->no_points > 0 )
					motion++;
			}
		}
		while( gtk_tree_model_iter_next( model, &it ) );
	if( img->final_transition.render && img->bye_bye_transition )
		fixed += img->final_transition.speed;

	if( photos == 0 )
	{
		img_message( img, TRUE, _("There are no photos to fit: the video only has clips.\n") );
		g_array_free( slides, TRUE );
		return;
	}
	d = ( music - fixed ) / photos;
	if( d < 0.5 )
	{
		gchar *len = img_convert_seconds_to_time( (gint)ceil( music ) );

		msg = g_strdup_printf( _("The music (%s) is too short for %d photos with these clips and transitions: "
								 "shorten the transitions, remove photos or add more music.\n"), len, photos );
		img_message( img, TRUE, "%s", msg );
		{
			GtkWidget *dlg = gtk_message_dialog_new( GTK_WINDOW( img->photeko_window ), GTK_DIALOG_MODAL,
													 GTK_MESSAGE_INFO, GTK_BUTTONS_OK, "%s", msg );
			g_signal_connect( dlg, "response", G_CALLBACK( gtk_window_destroy ), NULL );
			gtk_widget_show( dlg );
		}
		g_free( msg );
		g_free( len );
		g_array_free( slides, TRUE );
		return;
	}

	/* where each slide was and will be, to move the titles with them */
	a0 = g_new0( gdouble, slides->len ); b0 = g_new0( gdouble, slides->len );
	a1 = g_new0( gdouble, slides->len ); b1 = g_new0( gdouble, slides->len );
	{
		gdouble t = 0;

		for( i = 0; i < slides->len; i++ )
		{
			slide_struct *s = g_array_index( slides, slide_struct *, i );

			a0[i] = t;
			t += ( s->render ? s->speed : 0 ) + s->duration;
			b0[i] = t;
		}
	}

	{
		gdouble step = floor( d * 100 ) / 100, used = 0, t = 0;
		slide_struct *last = NULL;

		for( i = 0; i < slides->len; i++ )
		{
			slide_struct *s = g_array_index( slides, slide_struct *, i );

			if( s->video_path )
				continue;
			img_slide_apply_duration( img, s, step );
			if( s->no_points == 0 )
				last = s;
		}
		/* what rounding (and photos with motion, in whole seconds) left over */
		for( i = 0; i < slides->len; i++ )
		{
			slide_struct *s = g_array_index( slides, slide_struct *, i );
			used += s->duration + ( s->render ? s->speed : 0 );
		}
		if( img->final_transition.render && img->bye_bye_transition )
			used += img->final_transition.speed;
		if( last && fabs( music - used ) > 0.004 && last->duration + music - used >= 0.5 )
			img_slide_apply_duration( img, last, floor( ( last->duration + music - used ) * 100 + 0.5 ) / 100 );

		for( i = 0; i < slides->len; i++ )
		{
			slide_struct *s = g_array_index( slides, slide_struct *, i );

			a1[i] = t;
			t += ( s->render ? s->speed : 0 ) + s->duration;
			b1[i] = t;
		}
	}

	/* titles: the same place inside their slide */
	for( i = 0; i < (guint)img_layers_count(); i++ )
	{
		ImgLayer *l = img_layer_nth( i );
		gdouble   e = l->start + l->dur, ns = l->start, ne = e;
		guint     k;

		for( k = 0; k < slides->len; k++ )
			if( l->start < b0[k] || k == slides->len - 1 )
			{
				gdouble f = b0[k] > a0[k] ? ( l->start - a0[k] ) / ( b0[k] - a0[k] ) : 0;
				ns = a1[k] + CLAMP( f, 0, 1 ) * ( b1[k] - a1[k] );
				break;
			}
		for( k = 0; k < slides->len; k++ )
			if( e <= b0[k] || k == slides->len - 1 )
			{
				gdouble f = b0[k] > a0[k] ? ( e - a0[k] ) / ( b0[k] - a0[k] ) : 0;
				ne = a1[k] + CLAMP( f, 0, 1 ) * ( b1[k] - a1[k] );
				break;
			}
		l->start = MAX( 0, floor( ns * 100 + 0.5 ) / 100 );
		l->dur = MAX( 0.5, floor( ( ne - ns ) * 100 + 0.5 ) / 100 );
	}
	g_free( a0 ); g_free( b0 ); g_free( a1 ); g_free( b1 );

	img_set_total_slideshow_duration( img );
	img_taint_project( img );
	img_timeline_refresh();
	if( img->current_slide )
		gtk_spin_button_set_value( GTK_SPIN_BUTTON( img->duration ), img->current_slide->duration );
	{
		gchar *len = img_convert_seconds_to_time( (gint)ceil( music ) );

		msg = motion ? g_strdup_printf( _("%d photos now last about %.1f s each; photos with motion use whole seconds. The video ends with the music (%s)."), photos, d, len )
					 : g_strdup_printf( _("%d photos now last %.2f s each. The video ends with the music (%s)."), photos, d, len );
		img_message( img, FALSE, "%s\n", msg );
		gtk_statusbar_push( GTK_STATUSBAR( img->statusbar ), img->context_id, msg );
		g_free( msg );
		g_free( len );
	}
	g_array_free( slides, TRUE );
}
