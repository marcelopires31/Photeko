/*
 * Photeko - video clips as slides. See video.h
 */
#include <math.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>
#include <glib/gi18n.h>
#include <glib/gstdio.h>
#include <pango/pangocairo.h>
#include "video.h"
#include "media.h"
#include "template.h"
#include "musicmix.h"
#include <math.h>
#include "support.h"
#include "callbacks.h"
#include "gtk4-compat.h"

#define VFONT "Cormorant Garamond,Playfair Display,Libre Baskerville,Liberation Serif,DejaVu Serif,Serif"

static const gchar *model_names[IMG_VMODEL_COUNT] = {
	N_("Full frame"),
	N_("Interview (card on a dark stage)"),
	N_("Cinema (warm colour, vignette)"),
	N_("Social (blurred background)")
};

const gchar *
img_video_model_name( gint model )
{
	return( _( model_names[CLAMP( model, 0, IMG_VMODEL_COUNT - 1 )] ) );
}

/* ---- ffmpeg helpers ---------------------------------------------------- */

static gboolean
run_capture( gchar **argv, gchar **out )
{
	gint    status = 0;
	GError *err = NULL;
	gboolean ok = g_spawn_sync( NULL, argv, NULL, G_SPAWN_SEARCH_PATH | G_SPAWN_STDERR_TO_DEV_NULL,
								NULL, NULL, out, NULL, &status, &err );
	if( err )
		g_error_free( err );
	return( ok && status == 0 );
}


static gboolean
probe( const gchar *path, gdouble *len, gboolean *audio )
{
	gchar   *out = NULL;
	gchar   *a1[] = { "ffprobe", "-v", "error", "-show_entries", "format=duration", "-of",
					  "csv=p=0", (gchar *)path, NULL };
	gchar   *a2[] = { "ffprobe", "-v", "error", "-select_streams", "a", "-show_entries",
					  "stream=codec_type", "-of", "csv=p=0", (gchar *)path, NULL };
	gboolean ok;

	ok = run_capture( a1, &out );
	*len = ok && out ? g_ascii_strtod( out, NULL ) : 0;
	g_free( out );
	out = NULL;
	*audio = run_capture( a2, &out ) && out && strstr( out, "audio" );
	g_free( out );
	return( ok && *len > 0 );
}

static gchar *
cache_dir( void )
{
	gchar *d = g_build_filename( g_get_user_cache_dir(), "photeko", "posters", NULL );
	g_mkdir_with_parents( d, 0755 );
	return( d );
}

/* Poster file name: <hash>-m<model>.png. The model in the name is what lets the
 * image loader know how to compose the picture (see img_video_post_scale). */
static gchar *
poster_name( const gchar *path, gdouble start, gint model )
{
	GStatBuf st;
	gchar   *key, *md5, *dir, *file, *full;

	memset( &st, 0, sizeof( st ) );
	g_stat( path, &st );
	key = g_strdup_printf( "%s|%.3f|%ld", path, start, (long)st.st_mtime );
	md5 = g_compute_checksum_for_string( G_CHECKSUM_MD5, key, -1 );
	dir = cache_dir();
	file = g_strdup_printf( "%s-m%d.png", md5, model );
	full = g_build_filename( dir, file, NULL );
	g_free( key ); g_free( md5 ); g_free( dir ); g_free( file );
	return( full );
}

gchar *
img_video_poster( const gchar *path, gdouble start )
{
	return( poster_name( path, start, 0 ) );
}

/* Makes sure the poster of model @model exists. Returns its path. */
static gchar *
ensure_poster( const gchar *path, gdouble start, gint model )
{
	gchar *base = poster_name( path, start, 0 );
	gchar *want = poster_name( path, start, model );

	if( ! g_file_test( base, G_FILE_TEST_EXISTS ) )
	{
		gchar  ss[32];
		gchar *argv[] = { "ffmpeg", "-v", "error", "-y", "-ss", ss, "-i", (gchar *)path,
						  "-frames:v", "1", "-vf",
						  "scale=1920:1920:force_original_aspect_ratio=decrease:force_divisible_by=2",
						  base, NULL };
		gchar *out = NULL;

		g_ascii_formatd( ss, sizeof( ss ), "%.3f", start );
		run_capture( argv, &out );
		g_free( out );
		if( ! g_file_test( base, G_FILE_TEST_EXISTS ) )
		{
			g_free( base ); g_free( want );
			return( NULL );
		}
	}
	if( g_strcmp0( base, want ) && ! g_file_test( want, G_FILE_TEST_EXISTS ) )
	{
		GFile *a = g_file_new_for_path( base ), *b = g_file_new_for_path( want );
		g_file_copy( a, b, G_FILE_COPY_OVERWRITE, NULL, NULL, NULL, NULL );
		g_object_unref( a ); g_object_unref( b );
	}
	g_free( base );
	return( want );
}

gboolean
img_video_slide_setup( slide_struct *slide, const gchar *path )
{
	gdouble  len;
	gboolean audio;
	gchar   *poster;
	gint     w, h;

	if( ! probe( path, &len, &audio ) )
		return( FALSE );
	poster = ensure_poster( path, 0, 0 );
	if( ! poster || ! gdk_pixbuf_get_file_info( poster, &w, &h ) )
	{
		g_free( poster );
		return( FALSE );
	}
	g_free( slide->video_path );
	slide->video_path = g_strdup( path );
	slide->video_start = 0;
	slide->video_len = len;
	slide->video_w = w;
	slide->video_h = h;
	slide->video_has_audio = audio;
	slide->video_keep_audio = audio;
	slide->video_vol = 1.0;
	slide->video_music = 1.0;
	slide->video_model = IMG_VMODEL_FULL;
	slide->duration = MAX( 1.0, floor( len * 10 ) / 10 );
	img_set_slide_file_info( slide, poster );
	g_free( poster );
	return( TRUE );
}

/* Used when loading a project: poster (and size) of a clip */
gchar *
img_video_poster_for_slide( slide_struct *slide )
{
	gdouble t0 = slide->video_start;

	/* backwards: the first frame on screen is the end of the part */
	if( slide->video_reverse && slide->duration > 0 )
		t0 = MAX( slide->video_start, slide->video_start + img_video_src_len( slide ) - 0.05 );
	return( ensure_poster( slide->video_path, t0, slide->video_model ) );
}

/* ---- clip effects: speed, freeze, repeat, reverse, boomerang ------------ */

#define MIN_CLIP 0.5

gdouble
img_video_speed( const slide_struct *s )
{
	return( s && s->video_speed > 0.001 ? s->video_speed : 1.0 );
}

gint
img_video_passes( const slide_struct *s )
{
	return( MAX( 1, s->video_loops ) * ( s->video_boom ? 2 : 1 ) );
}

gboolean
img_video_has_fx( const slide_struct *s )
{
	return( s && s->video_path &&
			( fabs( img_video_speed( s ) - 1.0 ) > 0.001 || s->video_hold0 > 0.001 || s->video_hold1 > 0.001 ||
			  s->video_loops > 1 || s->video_reverse || s->video_boom ) );
}

gdouble
img_video_src_len( const slide_struct *s )
{
	gdouble play = s->duration - s->video_hold0 - s->video_hold1;

	return( MAX( 0.1, play * img_video_speed( s ) / img_video_passes( s ) ) );
}

gdouble
img_video_out_len( const slide_struct *s, gdouble src )
{
	return( s->video_hold0 + s->video_hold1 + src * img_video_passes( s ) / img_video_speed( s ) );
}

gdouble
img_video_max_out( const slide_struct *s, gdouble start )
{
	return( img_video_out_len( s, MAX( MIN_CLIP, s->video_len - start ) ) );
}

gdouble
img_video_front_start( const slide_struct *s, gdouble start0, gdouble dt )
{
	/* Only a clip that plays forward, once, starts later in the file when its
	 * front is cut; otherwise the front of the slide is the end of the part */
	if( s->video_reverse || img_video_passes( s ) > 1 )
		return( start0 );
	return( MAX( 0, start0 + dt * img_video_speed( s ) ) );
}

gchar *
img_video_fx_label( const slide_struct *s )
{
	GString *g;
	gdouble  v = img_video_speed( s );

	if( ! img_video_has_fx( s ) )
		return( NULL );
	g = g_string_new( NULL );
	if( fabs( v - 1.0 ) > 0.001 )
	{
		if( v < 1 )
			g_string_append_printf( g, "%d%%", (gint)floor( v * 100 + 0.5 ) );
		else
			g_string_append_printf( g, "%g×", floor( v * 100 + 0.5 ) / 100 );
	}
	if( s->video_boom )
		g_string_append_printf( g, "%s%s", g->len ? " · " : "", _("Boomerang") );
	else if( s->video_reverse )
		g_string_append_printf( g, "%s%s", g->len ? " · " : "", _("Reverse") );
	if( s->video_loops > 1 )
		g_string_append_printf( g, "%s%d×", g->len ? " · " : "", s->video_loops );
	if( s->video_hold0 > 0.001 || s->video_hold1 > 0.001 )
		g_string_append_printf( g, "%s%s", g->len ? " · " : "", _("Freeze") );
	return( g_string_free( g, FALSE ) );
}

/* Second of the file on screen @local seconds into the slide's still part */
gdouble
img_video_src_time( const slide_struct *s, gdouble local )
{
	gdouble v = img_video_speed( s ), src = img_video_src_len( s ), u, w, off;
	gint    P = img_video_passes( s ), k;
	gboolean back;

	u = CLAMP( local - s->video_hold0, 0, MAX( 0, s->duration - s->video_hold0 - s->video_hold1 ) ) * v;
	k = src > 0 ? (gint)floor( u / src ) : 0;
	if( k >= P )
	{
		k = P - 1;
		w = src;
	}
	else
		w = u - k * src;
	back = s->video_reverse ^ ( s->video_boom && ( k & 1 ) );
	off = back ? src - w : w;
	return( CLAMP( s->video_start + off, 0, MAX( 0, s->video_len - 0.04 ) ) );
}

/* Picture of the clip at that moment (a poster in the cache, with the model) */
gchar *
img_video_frame_file( const slide_struct *s, gdouble local )
{
	return( ensure_poster( s->video_path, img_video_src_time( s, local ), s->video_model ) );
}

/* --- reversed copies --- */

static gchar *
rev_name( const slide_struct *s )
{
	GStatBuf st;
	gchar   *key, *md5, *dir, *file, *full;

	memset( &st, 0, sizeof( st ) );
	g_stat( s->video_path, &st );
	key = g_strdup_printf( "rev|%s|%.3f|%.3f|%ld|%d", s->video_path, s->video_start, img_video_src_len( s ),
						   (long)st.st_mtime, s->video_has_audio );
	md5 = g_compute_checksum_for_string( G_CHECKSUM_MD5, key, -1 );
	dir = g_build_filename( g_get_user_cache_dir(), "photeko", "reversed", NULL );
	g_mkdir_with_parents( dir, 0755 );
	file = g_strdup_printf( "%s.mkv", md5 );
	full = g_build_filename( dir, file, NULL );
	g_free( key ); g_free( md5 ); g_free( dir ); g_free( file );
	return( full );
}

typedef struct
{
	gchar   *path, *out;
	gdouble  start, len;
	gboolean audio;
	img_window_struct *img;
} RevJob;

static GHashTable *rev_running = NULL;    /* output file -> TRUE while it is being made */
static GMutex      rev_mx;

static gboolean
run_ffmpeg( GPtrArray *a )
{
	gint     status = -1;
	gboolean ok;

	g_ptr_array_add( a, NULL );
	ok = g_spawn_sync( NULL, (gchar **)a->pdata, NULL, G_SPAWN_SEARCH_PATH | G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL,
					   NULL, NULL, NULL, NULL, &status, NULL );
	return( ok && g_spawn_check_wait_status( status, NULL ) );
}

static GPtrArray *
ff_args( void )
{
	GPtrArray *a = g_ptr_array_new_with_free_func( g_free );

	g_ptr_array_add( a, g_strdup( "ffmpeg" ) );
	g_ptr_array_add( a, g_strdup( "-v" ) );
	g_ptr_array_add( a, g_strdup( "error" ) );
	g_ptr_array_add( a, g_strdup( "-nostdin" ) );
	g_ptr_array_add( a, g_strdup( "-y" ) );
	return( a );
}

/* Reverses the part in pieces of 2 s (ffmpeg's reverse filter keeps every frame
 * of its input in memory), then joins the pieces from the last to the first. */
static gboolean
rev_make( const gchar *path, gdouble start, gdouble len, gboolean audio, const gchar *out )
{
	const gdouble C = 2.0;
	gint     n = MAX( 1, (gint)ceil( len / C - 0.001 ) ), i;
	gchar   *tmpdir = g_dir_make_tmp( "photeko-rev-XXXXXX", NULL );
	gchar   *part = g_strconcat( out, ".part.mkv", NULL );
	GString *list = g_string_new( NULL );
	gboolean ok = tmpdir != NULL;

	for( i = 0; ok && i < n; i++ )
	{
		gdouble    a = start + len - ( i + 1 ) * C, l = C;
		gchar      b1[32], b2[32], *name = g_strdup_printf( "%s/p%04d.mkv", tmpdir, i );
		GPtrArray *ar = ff_args();

		if( a < start )
		{
			l = C - ( start - a );
			a = start;
		}
		g_ptr_array_add( ar, g_strdup( "-ss" ) );
		g_ptr_array_add( ar, g_strdup( g_ascii_formatd( b1, sizeof( b1 ), "%.3f", a ) ) );
		g_ptr_array_add( ar, g_strdup( "-t" ) );
		g_ptr_array_add( ar, g_strdup( g_ascii_formatd( b2, sizeof( b2 ), "%.3f", l ) ) );
		g_ptr_array_add( ar, g_strdup( "-i" ) );
		g_ptr_array_add( ar, g_strdup( path ) );
		g_ptr_array_add( ar, g_strdup( "-vf" ) );
		g_ptr_array_add( ar, g_strdup( "reverse,format=yuv420p" ) );
		g_ptr_array_add( ar, g_strdup( "-c:v" ) );
		g_ptr_array_add( ar, g_strdup( "libx264" ) );
		g_ptr_array_add( ar, g_strdup( "-preset" ) );
		g_ptr_array_add( ar, g_strdup( "veryfast" ) );
		g_ptr_array_add( ar, g_strdup( "-crf" ) );
		g_ptr_array_add( ar, g_strdup( "16" ) );
		if( audio )
		{
			g_ptr_array_add( ar, g_strdup( "-af" ) );
			g_ptr_array_add( ar, g_strdup( "areverse" ) );
			g_ptr_array_add( ar, g_strdup( "-c:a" ) );
			g_ptr_array_add( ar, g_strdup( "pcm_s16le" ) );
			g_ptr_array_add( ar, g_strdup( "-ar" ) );
			g_ptr_array_add( ar, g_strdup( "48000" ) );
			g_ptr_array_add( ar, g_strdup( "-ac" ) );
			g_ptr_array_add( ar, g_strdup( "2" ) );
		}
		else
			g_ptr_array_add( ar, g_strdup( "-an" ) );
		g_ptr_array_add( ar, g_strdup( name ) );
		ok = run_ffmpeg( ar );
		g_ptr_array_free( ar, TRUE );
		g_string_append_printf( list, "file '%s'\n", name );
		g_free( name );
	}
	if( ok )
	{
		gchar     *lf = g_build_filename( tmpdir, "list.txt", NULL );
		GPtrArray *ar = ff_args();

		ok = g_file_set_contents( lf, list->str, -1, NULL );
		g_ptr_array_add( ar, g_strdup( "-f" ) );
		g_ptr_array_add( ar, g_strdup( "concat" ) );
		g_ptr_array_add( ar, g_strdup( "-safe" ) );
		g_ptr_array_add( ar, g_strdup( "0" ) );
		g_ptr_array_add( ar, g_strdup( "-i" ) );
		g_ptr_array_add( ar, g_strdup( lf ) );
		g_ptr_array_add( ar, g_strdup( "-c" ) );
		g_ptr_array_add( ar, g_strdup( "copy" ) );
		g_ptr_array_add( ar, g_strdup( part ) );
		ok = ok && run_ffmpeg( ar ) && g_rename( part, out ) == 0;
		g_ptr_array_free( ar, TRUE );
		g_free( lf );
	}
	/* tidy up the pieces */
	if( tmpdir )
	{
		GDir *d = g_dir_open( tmpdir, 0, NULL );
		const gchar *f;

		while( d && ( f = g_dir_read_name( d ) ) )
		{
			gchar *full = g_build_filename( tmpdir, f, NULL );
			g_unlink( full );
			g_free( full );
		}
		if( d )
			g_dir_close( d );
		g_rmdir( tmpdir );
	}
	g_unlink( part );
	g_free( part );
	g_free( tmpdir );
	g_string_free( list, TRUE );
	return( ok );
}

static gboolean
rev_done_idle( gpointer d )
{
	RevJob *j = d;

	if( g_file_test( j->out, G_FILE_TEST_EXISTS ) )
		img_message( j->img, FALSE, _("Reversed copy of the clip ready: %s\n"), j->path );
	else
		img_message( j->img, TRUE, _("Could not reverse the clip %s\n"), j->path );
	if( j->img->image_area )
		gtk_widget_queue_draw( j->img->image_area );
	g_free( j->path ); g_free( j->out );
	g_free( j );
	return( G_SOURCE_REMOVE );
}

static gpointer
rev_thread( gpointer d )
{
	RevJob *j = d;

	rev_make( j->path, j->start, j->len, j->audio, j->out );
	g_mutex_lock( &rev_mx );
	g_hash_table_remove( rev_running, j->out );
	g_mutex_unlock( &rev_mx );
	g_idle_add( rev_done_idle, j );
	return( NULL );
}

static gboolean
rev_needed( const slide_struct *s )
{
	return( s && s->video_path && ( s->video_reverse || s->video_boom ) );
}

/* Starts making the reversed copy in the background; nothing if it exists */
void
img_video_rev_request( img_window_struct *img, slide_struct *s )
{
	gchar  *out;
	RevJob *j;

	if( ! rev_needed( s ) )
		return;
	out = rev_name( s );
	if( g_file_test( out, G_FILE_TEST_EXISTS ) )
	{
		g_free( out );
		return;
	}
	g_mutex_lock( &rev_mx );
	if( ! rev_running )
		rev_running = g_hash_table_new_full( g_str_hash, g_str_equal, g_free, NULL );
	if( g_hash_table_contains( rev_running, out ) )
	{
		g_mutex_unlock( &rev_mx );
		g_free( out );
		return;
	}
	g_hash_table_add( rev_running, g_strdup( out ) );
	g_mutex_unlock( &rev_mx );

	j = g_new0( RevJob, 1 );
	j->path = g_strdup( s->video_path );
	j->out = out;
	j->start = s->video_start;
	j->len = img_video_src_len( s );
	j->audio = s->video_has_audio;
	j->img = img;
	img_set_statusbar_message( img, 0 );
	img_message( img, FALSE, _("Preparing the reversed copy of the clip %s...\n"), s->video_path );
	g_thread_unref( g_thread_new( "photeko-reverse", rev_thread, j ) );
}

/* Reversed copy of @s if it is ready (caller frees), NULL otherwise */
static gchar *
rev_ready( const slide_struct *s )
{
	gchar *out;

	if( ! rev_needed( s ) )
		return( NULL );
	out = rev_name( s );
	if( g_file_test( out, G_FILE_TEST_EXISTS ) )
		return( out );
	g_free( out );
	return( NULL );
}

/* Makes every missing reversed copy now (export, sound of the preview) */
void
img_video_rev_prepare_all( img_window_struct *img )
{
	GtkTreeModel *model = GTK_TREE_MODEL( img->thumbnail_model );
	GtkTreeIter   it;

	if( ! gtk_tree_model_get_iter_first( model, &it ) )
		return;
	do
	{
		slide_struct *s;
		gchar        *out;

		gtk_tree_model_get( model, &it, 1, &s, -1 );
		if( ! rev_needed( s ) )
			continue;
		out = rev_name( s );
		if( ! g_file_test( out, G_FILE_TEST_EXISTS ) )
		{
			gboolean busy;

			/* a copy already being made in the background: wait for it */
			do
			{
				g_mutex_lock( &rev_mx );
				busy = rev_running && g_hash_table_contains( rev_running, out );
				g_mutex_unlock( &rev_mx );
				if( busy )
					g_usleep( 100000 );
			}
			while( busy );
			if( ! g_file_test( out, G_FILE_TEST_EXISTS ) )
			{
				img_message( img, FALSE, _("Preparing the reversed copy of the clip %s...\n"), s->video_path );
				if( ! rev_make( s->video_path, s->video_start, img_video_src_len( s ), s->video_has_audio, out ) )
					img_message( img, TRUE, _("Could not reverse the clip %s\n"), s->video_path );
			}
		}
		g_free( out );
	}
	while( gtk_tree_model_iter_next( model, &it ) );
}

/* --- the ffmpeg graph of a clip with effects ---
 * Adds the inputs of @s to @args (their numbers start at *@nin, which is moved
 * on) and the filters to @g, ending in the label [@out]. @video picks the
 * picture or the sound; @pre is applied to each input's picture first (scale). */
static void
clip_graph( const slide_struct *s, GPtrArray *args, gint *nin, GString *g, gboolean video,
			const gchar *pre, const gchar *out )
{
	gint     P = img_video_passes( s ), k, fin = -1, rin = -1, nf = 0, nr = 0, cf = 0, cr = 0;
	gdouble  src = img_video_src_len( s ), v = img_video_speed( s );
	gchar   *rev = rev_ready( s );
	gboolean dir[64];
	gchar    b1[32], b2[32];
	const gchar *tag = video ? "v" : "a";

	P = MIN( P, 64 );
	for( k = 0; k < P; k++ )
	{
		dir[k] = s->video_reverse ^ ( s->video_boom && ( k & 1 ) );
		/* no reversed copy yet: the preview plays it forward meanwhile */
		if( dir[k] && ! rev )
			dir[k] = FALSE;
		if( dir[k] ) nr++; else nf++;
	}
	if( nf )
	{
		fin = (*nin)++;
		g_ptr_array_add( args, g_strdup( "-ss" ) );
		g_ptr_array_add( args, g_strdup( g_ascii_formatd( b1, sizeof( b1 ), "%.3f", s->video_start ) ) );
		g_ptr_array_add( args, g_strdup( "-t" ) );
		g_ptr_array_add( args, g_strdup( g_ascii_formatd( b2, sizeof( b2 ), "%.3f", src ) ) );
		g_ptr_array_add( args, g_strdup( "-i" ) );
		g_ptr_array_add( args, g_strdup( s->video_path ) );
	}
	if( nr )
	{
		rin = (*nin)++;
		g_ptr_array_add( args, g_strdup( "-i" ) );
		g_ptr_array_add( args, g_strdup( rev ) );
	}
	/* each input, prepared and split into the passes that use it */
	for( k = 0; k < 2; k++ )
	{
		gint idx = k == 0 ? fin : rin, cnt = k == 0 ? nf : nr, i;

		if( idx < 0 )
			continue;
		if( video )
			g_string_append_printf( g, "[%d:v]setpts=PTS-STARTPTS%s%s", idx, pre ? "," : "", pre ? pre : "" );
		else
			g_string_append_printf( g, "[%d:a]asetpts=PTS-STARTPTS,aresample=48000,aformat=sample_fmts=fltp:channel_layouts=stereo", idx );
		if( cnt > 1 )
		{
			g_string_append_printf( g, ",%ssplit=%d", video ? "" : "a", cnt );
			for( i = 0; i < cnt; i++ )
				g_string_append_printf( g, "[%s%s%c%d]", out, tag, k == 0 ? 'f' : 'r', i );
			g_string_append( g, ";" );
		}
		else
			g_string_append_printf( g, "[%s%s%c0];", out, tag, k == 0 ? 'f' : 'r' );
	}
	/* the passes in order */
	for( k = 0; k < P; k++ )
		g_string_append_printf( g, "[%s%s%c%d]", out, tag, dir[k] ? 'r' : 'f', dir[k] ? cr++ : cf++ );
	if( P > 1 )
		g_string_append_printf( g, "concat=n=%d:v=%d:a=%d", P, video ? 1 : 0, video ? 0 : 1 );
	else
		g_string_append( g, video ? "null" : "anull" );   /* one pass: nothing to join */
	if( video )
	{
		g_string_append_printf( g, ",setpts=(PTS-STARTPTS)/%s", g_ascii_formatd( b1, sizeof( b1 ), "%.5f", v ) );
		g_string_append_printf( g, "[%s]", out );
	}
	else
	{
		if( fabs( v - 1.0 ) > 0.001 )
		{
			if( s->video_raw_pitch )
				g_string_append_printf( g, ",asetrate=%d,aresample=48000", (gint)floor( 48000 * v + 0.5 ) );
			else
			{
				gdouble r = v;

				while( r < 0.5 - 1e-6 ) { g_string_append( g, ",atempo=0.5" ); r /= 0.5; }
				while( r > 2.0 + 1e-6 ) { g_string_append( g, ",atempo=2.0" ); r /= 2.0; }
				g_string_append_printf( g, ",atempo=%s", g_ascii_formatd( b1, sizeof( b1 ), "%.5f", r ) );
			}
		}
		/* silence while the picture is frozen */
		if( s->video_hold0 > 0.001 )
		{
			gint ms = (gint)floor( s->video_hold0 * 1000 + 0.5 );
			/* adelay only moves the timestamps in recent ffmpeg: number the
			 * samples again so the silence really is at the start */
			g_string_append_printf( g, ",adelay=%d|%d,asetpts=N/SR/TB", ms, ms );
		}
		g_string_append_printf( g, ",apad[%s]", out );
	}
	g_free( rev );
}

/* Freezing frames: after fps= so the copies have the right rate */
static void
hold_filter( const slide_struct *s, GString *g )
{
	gchar b1[32], b2[32];

	if( s->video_hold0 > 0.001 || s->video_hold1 > 0.001 )
		g_string_append_printf( g, ",tpad=start_mode=clone:start_duration=%s:stop_mode=clone:stop_duration=%s",
								g_ascii_formatd( b1, sizeof( b1 ), "%.3f", s->video_hold0 ),
								g_ascii_formatd( b2, sizeof( b2 ), "%.3f", s->video_hold1 + 0.6 ) );
}

/* ---- composing the picture --------------------------------------------- */

static void
geometry( gint model, gint W, gint H, gint vw, gint vh,
		  gint *bx, gint *by, gint *bw, gint *bh )
{
	gdouble ar = vh > 0 ? (gdouble)vw / vh : 16.0 / 9;
	gdouble maxw = W, maxh = H, w, h;

	if( model == IMG_VMODEL_CARD )
	{
		maxw = W * 0.92;
		maxh = H * 0.80;
	}
	w = maxw;
	h = w / ar;
	if( h > maxh )
	{
		h = maxh;
		w = h * ar;
	}
	*bw = MAX( 2, ( (gint)w ) & ~1 );
	*bh = MAX( 2, ( (gint)h ) & ~1 );
	*bx = ( W - *bw ) / 2;
	*by = ( H - *bh ) / 2;
}

static void
rounded_rect( cairo_t *cr, gdouble x, gdouble y, gdouble w, gdouble h, gdouble r )
{
	cairo_new_sub_path( cr );
	cairo_arc( cr, x + w - r, y + r, r, -G_PI / 2, 0 );
	cairo_arc( cr, x + w - r, y + h - r, r, 0, G_PI / 2 );
	cairo_arc( cr, x + r, y + h - r, r, G_PI / 2, G_PI );
	cairo_arc( cr, x + r, y + r, r, G_PI, 3 * G_PI / 2 );
	cairo_close_path( cr );
}

/* Background, clip picture and colour grade, all on @cr (a W x H frame).
 * @fs is the clip picture at bw x bh. */
static void
compose( cairo_t *cr, gint W, gint H, gint model, cairo_surface_t *fs,
		 gint bx, gint by, gint bw, gint bh, const gdouble *bg )
{
	gdouble r = MIN( bw, bh ) * 0.035;

	/* Background */
	switch( model )
	{
	case IMG_VMODEL_CARD:
	{
		cairo_pattern_t *p = cairo_pattern_create_linear( 0, 0, 0, H );
		cairo_pattern_add_color_stop_rgb( p, 0, 0.05, 0.06, 0.09 );
		cairo_pattern_add_color_stop_rgb( p, 1, 0.09, 0.10, 0.14 );
		cairo_set_source( cr, p );
		cairo_paint( cr );
		cairo_pattern_destroy( p );
		break;
	}
	case IMG_VMODEL_SOCIAL:
	{
		gint sw = MAX( 4, W / 28 ), sh = MAX( 4, H / 28 );
		cairo_surface_t *small = cairo_image_surface_create( CAIRO_FORMAT_RGB24, sw, sh );
		cairo_t *sc = cairo_create( small );
		gdouble  k = MAX( (gdouble)sw / bw, (gdouble)sh / bh );

		cairo_translate( sc, sw / 2.0, sh / 2.0 );
		cairo_scale( sc, k, k );
		cairo_set_source_surface( sc, fs, -bw / 2.0, -bh / 2.0 );
		cairo_pattern_set_filter( cairo_get_source( sc ), CAIRO_FILTER_BILINEAR );
		cairo_paint( sc );
		cairo_destroy( sc );
		cairo_save( cr );
		cairo_scale( cr, (gdouble)W / sw, (gdouble)H / sh );
		cairo_set_source_surface( cr, small, 0, 0 );
		cairo_pattern_set_filter( cairo_get_source( cr ), CAIRO_FILTER_BILINEAR );
		cairo_paint( cr );
		cairo_restore( cr );
		cairo_surface_destroy( small );
		cairo_set_source_rgba( cr, 0, 0, 0, 0.35 );
		cairo_paint( cr );
		break;
	}
	default:
		cairo_set_source_rgb( cr, bg[0], bg[1], bg[2] );
		cairo_paint( cr );
		break;
	}

	/* Picture */
	cairo_save( cr );
	if( model == IMG_VMODEL_CARD )
	{
		/* soft shadow, then the rounded card */
		gint i;
		for( i = 6; i >= 1; i-- )
		{
			rounded_rect( cr, bx - i * 2, by - i * 2 + 6, bw + i * 4, bh + i * 4, r + i * 2 );
			cairo_set_source_rgba( cr, 0, 0, 0, 0.07 );
			cairo_fill( cr );
		}
		rounded_rect( cr, bx, by, bw, bh, r );
		cairo_clip( cr );
	}
	cairo_set_source_surface( cr, fs, bx, by );
	cairo_paint( cr );
	cairo_restore( cr );
	if( model == IMG_VMODEL_CARD )
	{
		rounded_rect( cr, bx + 0.5, by + 0.5, bw - 1, bh - 1, r );
		cairo_set_source_rgba( cr, 1, 1, 1, 0.14 );
		cairo_set_line_width( cr, 1.5 );
		cairo_stroke( cr );
	}

	/* Colour grade */
	if( model == IMG_VMODEL_CINEMA )
	{
		cairo_pattern_t *p = cairo_pattern_create_radial( W / 2.0, H / 2.0, MIN( W, H ) * 0.30,
														  W / 2.0, H / 2.0, MAX( W, H ) * 0.72 );
		cairo_pattern_add_color_stop_rgba( p, 0, 0, 0, 0, 0 );
		cairo_pattern_add_color_stop_rgba( p, 1, 0, 0, 0, 0.60 );
		cairo_set_source_rgba( cr, 0.95, 0.60, 0.25, 0.08 );
		cairo_paint( cr );
		cairo_set_source( cr, p );
		cairo_paint( cr );
		cairo_pattern_destroy( p );
	}
}

/* Called by img_scale_image for every surface it loads: if the file is a clip
 * poster of a model other than "Full frame", recompose it. */
void
img_video_post_scale( const gchar *filename, cairo_surface_t *surface, const gdouble *bg )
{
	gint            model, W, H, vw, vh, bx, by, bw, bh;
	const gchar    *m;
	gchar          *dir;
	GdkPixbuf      *pb, *sc;
	cairo_surface_t *fs;
	cairo_t        *cr;

	if( ! filename || ! surface || ! bg )
		return;
	m = strstr( filename, "-m" );
	if( ! m || ! g_str_has_suffix( filename, ".png" ) )
		return;
	model = atoi( m + 2 );
	if( model <= 0 || model >= IMG_VMODEL_COUNT )
		return;
	dir = g_path_get_dirname( filename );
	if( ! g_str_has_suffix( dir, "posters" ) )
	{
		g_free( dir );
		return;
	}
	g_free( dir );

	W = cairo_image_surface_get_width( surface );
	H = cairo_image_surface_get_height( surface );
	pb = gdk_pixbuf_new_from_file( filename, NULL );
	if( ! pb )
		return;
	vw = gdk_pixbuf_get_width( pb );
	vh = gdk_pixbuf_get_height( pb );
	geometry( model, W, H, vw, vh, &bx, &by, &bw, &bh );
	sc = gdk_pixbuf_scale_simple( pb, bw, bh, GDK_INTERP_BILINEAR );
	g_object_unref( pb );
	fs = cairo_image_surface_create( CAIRO_FORMAT_RGB24, bw, bh );
	cr = cairo_create( fs );
	gdk_cairo_set_source_pixbuf( cr, sc, 0, 0 );
	cairo_paint( cr );
	cairo_destroy( cr );
	g_object_unref( sc );

	cr = cairo_create( surface );
	compose( cr, W, H, model, fs, bx, by, bw, bh, bg );
	cairo_destroy( cr );
	cairo_surface_destroy( fs );
}

/* ---- decoder ----------------------------------------------------------- */

/* ffmpeg decodes the clip into a pipe; a thread reads the frames into a small
 * queue so the preview never waits for the pipe (it shows the newest frame it
 * has, and drops the late ones). The export waits for every frame. The decoder
 * can be opened ahead, during the transition into the clip. */
#define DEC_QUEUE 6

static struct
{
	GPid          pid;
	gint          fd;
	slide_struct *slide;
	gint          bx, by, bw, bh, W, H;
	gdouble       rate;
	guchar       *buf;          /* frame on show */
	gint          shown;        /* its index, -1 none */
	gboolean      eof;
	/* reader thread */
	GThread      *th;
	GMutex        mx;
	GCond         cv;
	guchar       *q[DEC_QUEUE];
	gint          qi[DEC_QUEUE];
	gint          qn, decoded;
	gboolean      stop, done;
} dec = { 0, -1, NULL, 0, 0, 0, 0, 0, 0, 0, NULL, -1, FALSE, NULL, { 0 }, { 0 }, { NULL }, { 0 }, 0, 0, FALSE, FALSE };

static gboolean
read_all( gint fd, guchar *b, gsize want )
{
	gsize got = 0;

	while( got < want )
	{
		gssize r = read( fd, b + got, want - got );
		if( r <= 0 )
			return( FALSE );
		got += r;
	}
	return( TRUE );
}

static gpointer
dec_reader( gpointer d )
{
	gsize sz = (gsize)dec.bw * dec.bh * 4;
	(void)d;

	for( ;; )
	{
		guchar *b = g_malloc( sz );

		if( ! read_all( dec.fd, b, sz ) )
		{
			g_free( b );
			break;
		}
		g_mutex_lock( &dec.mx );
		while( dec.qn >= DEC_QUEUE && ! dec.stop )
			g_cond_wait( &dec.cv, &dec.mx );
		if( dec.stop )
		{
			g_mutex_unlock( &dec.mx );
			g_free( b );
			break;
		}
		dec.q[dec.qn] = b;
		dec.qi[dec.qn] = dec.decoded++;
		dec.qn++;
		g_cond_broadcast( &dec.cv );
		g_mutex_unlock( &dec.mx );
	}
	g_mutex_lock( &dec.mx );
	dec.done = TRUE;
	g_cond_broadcast( &dec.cv );
	g_mutex_unlock( &dec.mx );
	return( NULL );
}

void
img_video_close( void )
{
	gint i;

	if( dec.pid )
		kill( dec.pid, SIGKILL );
	if( dec.th )
	{
		g_mutex_lock( &dec.mx );
		dec.stop = TRUE;
		g_cond_broadcast( &dec.cv );
		g_mutex_unlock( &dec.mx );
		g_thread_join( dec.th );
		dec.th = NULL;
	}
	if( dec.fd >= 0 )
		close( dec.fd );
	if( dec.pid )
	{
		waitpid( dec.pid, NULL, 0 );
		g_spawn_close_pid( dec.pid );
	}
	for( i = 0; i < dec.qn; i++ )
		g_free( dec.q[i] );
	g_free( dec.buf );
	dec.pid = 0; dec.fd = -1; dec.slide = NULL; dec.buf = NULL; dec.shown = -1;
	dec.eof = FALSE; dec.qn = 0; dec.decoded = 0; dec.stop = FALSE; dec.done = FALSE;
}

static gboolean
decoder_open_for( slide_struct *s, gint W, gint H, gdouble rate )
{
	gchar         ss[32], tt[32], vf[160];
	gchar        *argv[24];
	gint          n = 0, out = -1;
	GError       *err = NULL;
	gchar         fps[32];
	static gboolean init = FALSE;

	if( ! init )
	{
		g_mutex_init( &dec.mx );
		g_cond_init( &dec.cv );
		init = TRUE;
	}
	img_video_close();
	geometry( s->video_model, W, H, s->video_w, s->video_h, &dec.bx, &dec.by, &dec.bw, &dec.bh );
	g_ascii_formatd( ss, sizeof( ss ), "%.3f", s->video_start );
	g_ascii_formatd( tt, sizeof( tt ), "%.3f", s->duration + 0.5 );
	g_ascii_formatd( fps, sizeof( fps ), "%.5f", rate );
	g_snprintf( vf, sizeof( vf ), "fps=%s,scale=%d:%d:flags=bilinear", fps, dec.bw, dec.bh );

	if( img_video_has_fx( s ) )
	{
		/* speed, freeze, repeat, reverse: one graph (see clip_graph) */
		GPtrArray *a = g_ptr_array_new_with_free_func( g_free );
		GString   *g = g_string_new( NULL );
		gchar     *pre = g_strdup_printf( "scale=%d:%d:flags=bilinear,setsar=1", dec.bw, dec.bh );
		gint       nin = 0;
		gboolean   ok;

		g_ptr_array_add( a, g_strdup( "ffmpeg" ) );
		g_ptr_array_add( a, g_strdup( "-v" ) );
		g_ptr_array_add( a, g_strdup( "quiet" ) );
		g_ptr_array_add( a, g_strdup( "-nostdin" ) );
		clip_graph( s, a, &nin, g, TRUE, pre, "cv" );
		g_string_append_printf( g, ";[cv]fps=%s", fps );
		hold_filter( s, g );
		g_string_append( g, "[vo]" );
		if( g_getenv( "PHOTEKO_DEBUG" ) ) g_printerr( "CLIPV %s\n", g->str );
		g_ptr_array_add( a, g_strdup( "-filter_complex" ) );
		g_ptr_array_add( a, g_string_free( g, FALSE ) );
		g_ptr_array_add( a, g_strdup( "-map" ) );
		g_ptr_array_add( a, g_strdup( "[vo]" ) );
		g_ptr_array_add( a, g_strdup( "-t" ) );
		g_ptr_array_add( a, g_strdup( tt ) );
		g_ptr_array_add( a, g_strdup( "-f" ) );
		g_ptr_array_add( a, g_strdup( "rawvideo" ) );
		g_ptr_array_add( a, g_strdup( "-pix_fmt" ) );
		g_ptr_array_add( a, g_strdup( "bgra" ) );
		g_ptr_array_add( a, g_strdup( "pipe:1" ) );
		g_ptr_array_add( a, NULL );
		ok = g_spawn_async_with_pipes( NULL, (gchar **)a->pdata, NULL,
									   G_SPAWN_SEARCH_PATH | G_SPAWN_DO_NOT_REAP_CHILD,
									   NULL, NULL, &dec.pid, NULL, &out, NULL, &err );
		g_ptr_array_free( a, TRUE );
		g_free( pre );
		if( ! ok )
		{
			if( err )
				g_error_free( err );
			dec.pid = 0;
			dec.fd = -1;
			return( FALSE );
		}
	}
	else
	{
		argv[n++] = "ffmpeg";  argv[n++] = "-v"; argv[n++] = "quiet"; argv[n++] = "-nostdin";
		argv[n++] = "-ss";     argv[n++] = ss;
		argv[n++] = "-i";      argv[n++] = s->video_path;
		argv[n++] = "-t";      argv[n++] = tt;
		argv[n++] = "-an";
		argv[n++] = "-vf";     argv[n++] = vf;
		argv[n++] = "-f";      argv[n++] = "rawvideo";
		argv[n++] = "-pix_fmt"; argv[n++] = "bgra";
		argv[n++] = "pipe:1";
		argv[n] = NULL;

		if( ! g_spawn_async_with_pipes( NULL, argv, NULL,
										G_SPAWN_SEARCH_PATH | G_SPAWN_DO_NOT_REAP_CHILD,
										NULL, NULL, &dec.pid, NULL, &out, NULL, &err ) )
		{
			if( err )
				g_error_free( err );
			dec.pid = 0;
			dec.fd = -1;
			return( FALSE );
		}
	}
	dec.fd = out;
	dec.slide = s;
	dec.W = W;
	dec.H = H;
	dec.rate = rate;
	dec.th = g_thread_new( "photeko-clip", dec_reader, NULL );
	return( TRUE );
}

/* Starts decoding @s ahead of time (during the transition into it) */
void
img_video_preopen( img_window_struct *img, slide_struct *s, gdouble rate )
{
	(void)img;
	if( ! s || ! s->video_path || ! img->image2 )
		return;
	if( dec.slide == s && dec.th && dec.shown < 0 && dec.rate == rate )
		return;
	decoder_open_for( s, cairo_image_surface_get_width( img->image2 ),
					  cairo_image_surface_get_height( img->image2 ), rate );
}

/* Frame @idx of the clip into dec.buf; @wait blocks until it is decoded
 * (export), otherwise the newest frame already decoded is used. */
static gboolean
dec_get( gint idx, gboolean wait )
{
	gboolean got = FALSE;

	g_mutex_lock( &dec.mx );
	for( ;; )
	{
		/* drop what is older than idx, keep the newest as the frame on show */
		while( dec.qn > 0 && dec.qi[0] <= idx )
		{
			gint k;

			g_free( dec.buf );
			dec.buf = dec.q[0];
			dec.shown = dec.qi[0];
			for( k = 1; k < dec.qn; k++ )
			{
				dec.q[k - 1] = dec.q[k];
				dec.qi[k - 1] = dec.qi[k];
			}
			dec.qn--;
			got = TRUE;
			g_cond_broadcast( &dec.cv );
		}
		if( dec.shown >= idx || dec.done || ! wait )
			break;
		g_cond_wait( &dec.cv, &dec.mx );
	}
	if( dec.done && dec.qn == 0 && dec.shown < idx )
		dec.eof = TRUE;
	g_mutex_unlock( &dec.mx );
	return( got );
}

void
img_video_next_frame( img_window_struct *img, gdouble rate )
{
	slide_struct    *s = img->current_slide;
	cairo_surface_t *dst = img->image2, *fs;
	cairo_t         *cr;
	gint             W, H, idx;

	if( ! s || ! s->video_path || ! dst )
		return;
	W = cairo_image_surface_get_width( dst );
	H = cairo_image_surface_get_height( dst );
	idx = MAX( 0, img->slide_cur_frame - img->slide_trans_frames );

	/* A new run of the slide (or a jump back) needs a new decoder */
	if( dec.slide != s || dec.fd < 0 || idx < dec.shown || dec.W != W || dec.H != H || dec.rate != rate )
	{
		if( ! decoder_open_for( s, W, H, rate ) )
			return;
	}
	if( ! dec_get( idx, img->export_is_running ) || ! dec.buf )
		return;              /* nothing new yet (or the clip ended): the last frame stays */
	fs = cairo_image_surface_create_for_data( dec.buf, CAIRO_FORMAT_RGB24, dec.bw, dec.bh, dec.bw * 4 );
	cr = cairo_create( dst );
	compose( cr, W, H, s->video_model, fs, dec.bx, dec.by, dec.bw, dec.bh, img->background_color );
	cairo_destroy( cr );
	cairo_surface_destroy( fs );
}

/* ---- lower third and corner mark ---------------------------------------- */

static gdouble
fade( gdouble t, gdouble t0, gdouble t1, gdouble f )
{
	gdouble a = CLAMP( ( t - t0 ) / f, 0, 1 ) * CLAMP( ( t1 - t ) / f, 0, 1 );
	return( a * a * ( 3 - 2 * a ) );
}

static PangoLayout *
vlayout( cairo_t *cr, const gchar *text, gdouble px, gdouble width, PangoAlignment al, gboolean bold )
{
	PangoLayout          *l = pango_cairo_create_layout( cr );
	PangoFontDescription *fd = pango_font_description_from_string( VFONT );

	pango_font_description_set_absolute_size( fd, px * PANGO_SCALE );
	if( bold )
		pango_font_description_set_weight( fd, PANGO_WEIGHT_SEMIBOLD );
	pango_layout_set_font_description( l, fd );
	pango_layout_set_width( l, (gint)( width * PANGO_SCALE ) );
	pango_layout_set_alignment( l, al );
	pango_layout_set_text( l, text, -1 );
	pango_font_description_free( fd );
	return( l );
}

static void
vshow( cairo_t *cr, PangoLayout *l, gdouble x, gdouble y, gdouble a )
{
	cairo_set_source_rgba( cr, 0, 0, 0, 0.45 * a );
	cairo_move_to( cr, x + 1.5, y + 2 );
	pango_cairo_show_layout( cr, l );
	cairo_set_source_rgba( cr, 1, 1, 1, a );
	cairo_move_to( cr, x, y );
	pango_cairo_show_layout( cr, l );
}

void
img_video_draw_overlays( cairo_t *cr, gint W, gint H, const slide_struct *s, gdouble t )
{
	if( s )
		img_video_draw_caption( cr, W, H, s, t, s->duration );
}

/* Lower third and corner mark of @s, @t seconds into a caption that lasts @end
 * (a title layer on the timeline). */
void
img_video_draw_caption( cairo_t *cr, gint W, gint H, const slide_struct *s, gdouble t, gdouble end )
{
	img_video_draw_caption_part( cr, W, H, s, t, end, 3 );
}

/* @part: 1 the lower third, 2 the corner mark, 3 both */
void
img_video_draw_caption_part( cairo_t *cr, gint W, gint H, const slide_struct *s, gdouble t, gdouble end, gint part )
{
	gint bx, by, bw, bh;

	if( ! s || ! s->video_path )
		return;
	geometry( s->video_model, W, H, s->video_w, s->video_h, &bx, &by, &bw, &bh );

	/* Lower third: name (big) and subtitle, left side, slides in */
	if( ( part & 1 ) && ( ( s->video_lower1 && *s->video_lower1 ) || ( s->video_lower2 && *s->video_lower2 ) ) )
	{
		gdouble a = fade( t, MIN( 0.8, end * 0.15 ), MAX( end * 0.5, end - 0.9 ), 0.6 );
		if( a > 0.001 )
		{
			gdouble x = bx + bw * 0.05 + ( 1 - a ) * bw * 0.03, y = by + bh * 0.58;
			gdouble w = bw * 0.6;
			if( s->video_lower1 && *s->video_lower1 )
			{
				PangoLayout *l = vlayout( cr, s->video_lower1, bh * 0.10, w, PANGO_ALIGN_LEFT, FALSE );
				gint lw, lh;
				pango_layout_get_pixel_size( l, &lw, &lh );
				vshow( cr, l, x, y, a );
				y += lh;
				g_object_unref( l );
			}
			if( s->video_lower2 && *s->video_lower2 )
			{
				PangoLayout *l = vlayout( cr, s->video_lower2, bh * 0.05, w, PANGO_ALIGN_LEFT, FALSE );
				vshow( cr, l, x + 2, y + bh * 0.005, a * 0.9 );
				g_object_unref( l );
			}
		}
	}

	/* Corner mark: top right, ';' breaks lines */
	if( ( part & 2 ) && s->video_mark && *s->video_mark )
	{
		gdouble a = fade( t, MIN( 0.3, end * 0.05 ), MAX( end * 0.6, end - 0.2 ), 0.6 );
		if( a > 0.001 )
		{
			gchar       *txt = g_strdup( s->video_mark );
			gchar       *p;
			PangoLayout *l;
			gint         lw, lh;

			for( p = txt; *p; p++ )
				if( *p == ';' )
					*p = '\n';
			l = vlayout( cr, txt, bh * 0.055, bw * 0.4, PANGO_ALIGN_RIGHT, TRUE );
			pango_layout_get_pixel_size( l, &lw, &lh );
			vshow( cr, l, bx + bw - bw * 0.04 - bw * 0.4, by + bh * 0.05, a );
			g_object_unref( l );
			g_free( txt );
		}
	}
}

/* ---- sound -------------------------------------------------------------- */

gchar *
img_video_build_audio( img_window_struct *img, gchar **duck )
{
	GtkTreeModel *model = GTK_TREE_MODEL( img->thumbnail_model );
	GtkTreeIter   it;
	GPtrArray    *args = g_ptr_array_new();
	GString      *graph = g_string_new( NULL ), *labels = g_string_new( NULL ), *dk = g_string_new( NULL );
	gdouble       off = 0;
	gint          n = 0, nin = 0;
	gchar        *wav = NULL;

	*duck = NULL;
	if( img->tl_mute_clips )
	{
		/* A1 is muted on the timeline: no clip sound and no ducking */
		g_ptr_array_free( args, TRUE );
		g_string_free( graph, TRUE );
		g_string_free( labels, TRUE );
		g_string_free( dk, TRUE );
		return( NULL );
	}
	g_ptr_array_add( args, g_strdup( "ffmpeg" ) );
	g_ptr_array_add( args, g_strdup( "-v" ) );
	g_ptr_array_add( args, g_strdup( "error" ) );
	g_ptr_array_add( args, g_strdup( "-y" ) );

	if( gtk_tree_model_get_iter_first( model, &it ) )
	{
		do
		{
			slide_struct *s;
			gdouble       start;

			gtk_tree_model_get( model, &it, 1, &s, -1 );
			start = off + ( s->render ? s->speed : 0 );
			if( s->video_path && s->video_has_audio && s->video_keep_audio )
			{
				gchar b[32], b2[32];
				gint  ms = (gint)( start * 1000 );

				if( img_video_has_fx( s ) )
				{
					/* speed, freeze, repeat, reverse (see clip_graph) */
					gchar lab[16];

					g_snprintf( lab, sizeof( lab ), "cx%d", n );
					clip_graph( s, args, &nin, graph, FALSE, NULL, lab );
					g_string_append_printf( graph, ";[%s]atrim=duration=%s,asetpts=PTS-STARTPTS", lab,
											g_ascii_formatd( b2, sizeof( b2 ), "%.3f", s->duration ) );
				}
				else
				{
					/* only the part of the file that is used: much faster on long videos */
					gchar t0[32], t1[32];
					g_ascii_formatd( t0, sizeof( t0 ), "%.3f", s->video_start );
					g_ascii_formatd( t1, sizeof( t1 ), "%.3f", s->duration + 0.5 );
					g_ptr_array_add( args, g_strdup( "-ss" ) );
					g_ptr_array_add( args, g_strdup( t0 ) );
					g_ptr_array_add( args, g_strdup( "-t" ) );
					g_ptr_array_add( args, g_strdup( t1 ) );
					g_ptr_array_add( args, g_strdup( "-i" ) );
					g_ptr_array_add( args, g_strdup( s->video_path ) );
					g_string_append_printf( graph,
						"[%d:a]atrim=duration=%s,asetpts=PTS-STARTPTS,aresample=48000,"
						"aformat=channel_layouts=stereo",
						nin++, g_ascii_formatd( b2, sizeof( b2 ), "%.3f", s->duration ) );
				}
				{
					img_audio_fx_filters( graph, s->video_fx, s->video_norm );
					if( s->video_fx & FX_MUTE )
						g_string_append( graph, ",volume=0" );
					else
					{
						gchar vv[32];
						g_ascii_formatd( vv, sizeof( vv ), "%.4f", s->video_vol * pow( 10.0, s->video_db / 20.0 ) );
						g_string_append_printf( graph, ",volume=%s", vv );
					}
					if( s->video_fin > 0.01 )
						g_string_append_printf( graph, ",afade=t=in:st=0:d=%s", g_ascii_formatd( b, sizeof( b ), "%.3f", s->video_fin ) );
					else if( s->video_start > 0.05 || s->video_reverse )
						/* cut inside the file: a tiny fade so it does not click */
						g_string_append( graph, ",afade=t=in:st=0:d=0.012" );
					if( s->video_fout <= 0.01 && s->video_start + img_video_src_len( s ) < s->video_len - 0.05 )
					{
						gchar o1[32];
						g_ascii_formatd( o1, sizeof( o1 ), "%.3f", MAX( 0, s->duration - s->video_hold1 - 0.012 ) );
						g_string_append_printf( graph, ",afade=t=out:st=%s:d=0.012", o1 );
					}
					if( s->video_fout > 0.01 )
					{
						gchar o1[32];
						g_ascii_formatd( o1, sizeof( o1 ), "%.3f", MAX( 0, s->duration - s->video_fout ) );
						g_string_append_printf( graph, ",afade=t=out:st=%s:d=%s", o1, g_ascii_formatd( b2, sizeof( b2 ), "%.3f", s->video_fout ) );
					}
					g_string_append_printf( graph, ",adelay=%d|%d[a%d];", ms, ms, n );
				}
				g_string_append_printf( labels, "[a%d]", n );
				/* No ducking: the music keeps its own volume (the user mutes or lowers what he wants) */
				(void)dk;
				n++;
			}
			off += s->duration + ( s->render ? s->speed : 0 );
		}
		while( gtk_tree_model_iter_next( model, &it ) );
	}

	if( n == 0 )
	{
		g_ptr_array_free( args, TRUE );
		g_string_free( graph, TRUE ); g_string_free( labels, TRUE ); g_string_free( dk, TRUE );
		return( NULL );
	}

	wav = g_build_filename( g_get_tmp_dir(), "photeko_clips.wav", NULL );
	{
		gchar tot[32];

		/* ffmpeg wants a dot as decimal separator, whatever the language of the system */
		g_ascii_formatd( tot, sizeof( tot ), "%.3f", img->total_secs );
		if( n == 1 )
			g_string_append_printf( graph, "%saresample=48000:async=1:first_pts=0,apad,atrim=0:%s[out]", labels->str, tot );
		else
			g_string_append_printf( graph, "%samix=inputs=%d:normalize=0:duration=longest,aresample=48000:async=1:first_pts=0,apad,atrim=0:%s[out]",
									labels->str, n, tot );
	}
	g_ptr_array_add( args, g_strdup( "-filter_complex" ) );
	g_ptr_array_add( args, g_strdup( graph->str ) );
	g_ptr_array_add( args, g_strdup( "-map" ) );
	g_ptr_array_add( args, g_strdup( "[out]" ) );
	g_ptr_array_add( args, g_strdup( "-c:a" ) );
	g_ptr_array_add( args, g_strdup( "pcm_s16le" ) );
	g_ptr_array_add( args, g_strdup( "-ar" ) );
	g_ptr_array_add( args, g_strdup( "48000" ) );
	g_ptr_array_add( args, g_strdup( wav ) );
	g_ptr_array_add( args, NULL );

	{
		gchar   *errl = NULL;
		gboolean ok = img_audio_job( (gchar **)args->pdata, wav, &errl );

		if( g_getenv( "PHOTEKO_DEBUG" ) ) g_printerr( "CLIPFC %s\n", graph->str );
		if( ! ok || ( ! img_audio_jobs_deferring() && ! g_file_test( wav, G_FILE_TEST_EXISTS ) ) )
		{
			img_message( img, TRUE, _("Could not prepare the sound of the video clips: %s\n"), errl ? errl : "?" );
			g_free( wav );
			wav = NULL;
		}
		g_free( errl );
	}
	if( wav )
		*duck = g_string_free( dk, FALSE );
	else
		g_string_free( dk, TRUE );
	g_ptr_array_set_free_func( args, g_free );
	g_ptr_array_free( args, TRUE );
	g_string_free( graph, TRUE );
	g_string_free( labels, TRUE );
	return( wav );
}

/* ---- import ------------------------------------------------------------- */

void
img_video_import( GtkMenuItem *item, img_window_struct *img )
{
	GtkWidget     *dlg;
	GtkFileFilter *vf, *all;
	GSList        *files = NULL;
	(void)item;

	dlg = gtk_file_chooser_dialog_new( _("Import video clips"),
									   GTK_WINDOW( img->photeko_window ),
									   GTK_FILE_CHOOSER_ACTION_OPEN,
									   "_Cancel", GTK_RESPONSE_CANCEL,
									   "_Open", GTK_RESPONSE_ACCEPT, NULL );
	vf = gtk_file_filter_new();
	gtk_file_filter_set_name( vf, _("Video files") );
	gtk_file_filter_add_mime_type( vf, "video/*" );
	gtk_file_chooser_add_filter( GTK_FILE_CHOOSER( dlg ), vf );
	all = gtk_file_filter_new();
	gtk_file_filter_set_name( all, _("All files") );
	gtk_file_filter_add_pattern( all, "*" );
	gtk_file_chooser_add_filter( GTK_FILE_CHOOSER( dlg ), all );
	gtk_file_chooser_set_select_multiple( GTK_FILE_CHOOSER( dlg ), TRUE );
	if( img->current_dir )
		gtk_file_chooser_set_current_folder( GTK_FILE_CHOOSER( dlg ), img->current_dir );
	if( gtk_dialog_run( GTK_DIALOG( dlg ) ) == GTK_RESPONSE_ACCEPT )
	{
		files = gtk_file_chooser_get_filenames( GTK_FILE_CHOOSER( dlg ) );
		g_free( img->current_dir );
		img->current_dir = gtk_file_chooser_get_current_folder( GTK_FILE_CHOOSER( dlg ) );
	}
	gtk_widget_destroy( dlg );
	if( ! files )
		return;
	img_video_add_files( img, files );
}

/* Adds the video files of @files (freed) as slides at the end. Returns how many. */
gint
img_video_add_files( img_window_struct *img, GSList *files )
{
	{
		GSList *l;
		gint    before = img->slides_nr, added = 0;

		for( l = files; l; l = l->next )
		{
			slide_struct *s = img_create_new_slide();
			GdkPixbuf    *thumb = NULL;
			GtkTreeIter   iter;

			if( ! img_video_slide_setup( s, l->data ) ||
				! img_scale_image( s->p_filename, img->video_ratio, 88, 0, img->distort_images,
								   img->background_color, &thumb, NULL ) )
			{
				img_message( img, TRUE, _("Cannot read the video %s (is ffmpeg installed?)"), (gchar *)l->data );
				img_free_slide_struct( s );
				g_slice_free( slide_struct, s );
				continue;
			}
			gtk_list_store_append( img->thumbnail_model, &iter );
			gtk_list_store_set( img->thumbnail_model, &iter, 0, thumb, 1, s, 2, NULL, 3, FALSE, -1 );
			g_object_unref( thumb );
			img->slides_nr++;
			added++;
			img_media_add( img, l->data );
		}
		g_slist_free_full( files, g_free );
		if( added )
		{
			img_set_total_slideshow_duration( img );
			img_set_statusbar_message( img, 0 );
			img_taint_project( img );
			img_select_nth_slide( img, before );
		}
		return( added );
	}
}

/* ---- side panel --------------------------------------------------------- */

static GtkWidget *vp_music;
static GtkWidget *vp_section, *vp_model, *vp_keep, *vp_vol, *vp_l1, *vp_l2, *vp_mark;
static GtkWidget *vp_start, *vp_end, *vp_split, *vp_split_btn, *vp_info_unused;
static GtkWidget *vp_speed, *vp_pitch, *vp_hold0, *vp_hold1, *vp_loops, *vp_rev, *vp_boom;
static gboolean   vp_updating = FALSE;

static void
vp_redraw( img_window_struct *img )
{
	img_taint_project( img );
	gtk_widget_queue_draw( img->image_area );
}

static void
vp_reload_current( img_window_struct *img )
{
	slide_struct *s = img->current_slide;

	if( ! s || ! s->p_filename )
		return;
	if( img->current_image )
		cairo_surface_destroy( img->current_image );
	img->current_image = NULL;
	img_scale_image( s->p_filename, img->video_ratio, 0, img->video_size[1], img->distort_images,
					 img->background_color, NULL, &img->current_image );
}

static void
vp_model_changed( GtkComboBox *c, img_window_struct *img )
{
	slide_struct *s = img->current_slide;
	gint          m = gtk_combo_box_get_active( c );
	gchar        *poster;

	if( vp_updating || ! s || ! s->video_path || m < 0 )
		return;
	s->video_model = m;
	poster = ensure_poster( s->video_path, s->video_reverse ? MAX( s->video_start, s->video_start + img_video_src_len( s ) - 0.05 ) : s->video_start, m );
	if( poster )
	{
		g_free( s->o_filename ); g_free( s->p_filename );
		s->o_filename = g_strdup( poster );
		s->p_filename = poster;
	}
	/* A first look at the interview model gets example texts */
	if( m == IMG_VMODEL_CARD && ! ( s->video_lower1 && *s->video_lower1 ) &&
		! ( s->video_lower2 && *s->video_lower2 ) && ! ( s->video_mark && *s->video_mark ) )
	{
		s->video_lower1 = g_strdup( _("Name Surname") );
		s->video_lower2 = g_strdup( _("Role or subject") );
		s->video_mark = g_strdup( _("YOUR BRAND") );
		img_layer_clip_caption_sync( img, s );
		img_video_ui_update( img );
	}
	vp_reload_current( img );
	vp_redraw( img );
}

static void
vp_keep_toggled( GtkCheckButton *b, img_window_struct *img )
{
	if( vp_updating || ! img->current_slide || ! img->current_slide->video_path )
		return;
	img->current_slide->video_keep_audio = gtk_check_button_get_active( b );
	gtk_widget_set_sensitive( vp_vol, img->current_slide->video_keep_audio );
	gtk_widget_set_sensitive( vp_music, img->current_slide->video_keep_audio );
	img_taint_project( img );
}

static void
vp_music_changed( GtkRange *r, img_window_struct *img )
{
	if( vp_updating || ! img->current_slide || ! img->current_slide->video_path )
		return;
	img->current_slide->video_music = gtk_range_get_value( r ) / 100.0;
	img_taint_project( img );
}

static void
vp_vol_changed( GtkRange *r, img_window_struct *img )
{
	if( vp_updating || ! img->current_slide || ! img->current_slide->video_path )
		return;
	img->current_slide->video_vol = gtk_range_get_value( r ) / 100.0;
	img_taint_project( img );
}

static void
vp_text_changed( GtkEditable *e, img_window_struct *img )
{
	slide_struct *s = img->current_slide;
	gchar       **dst;

	if( vp_updating || ! s || ! s->video_path )
		return;
	dst = (GtkWidget *)e == vp_l1 ? &s->video_lower1 : (GtkWidget *)e == vp_l2 ? &s->video_lower2 : &s->video_mark;
	g_free( *dst );
	*dst = g_strdup( gtk_editable_get_text( e ) );
	/* the lower third is a layer on the title track: created with the first text */
	img_layer_clip_caption_sync( img, s );
	vp_redraw( img );
}


/* ---- trim and split ------------------------------------------------------ */

static gboolean
vp_find_iter( img_window_struct *img, slide_struct *s, GtkTreeIter *it )
{
	GtkTreeModel *m = GTK_TREE_MODEL( img->thumbnail_model );

	if( ! gtk_tree_model_get_iter_first( m, it ) )
		return( FALSE );
	do
	{
		slide_struct *x;
		gtk_tree_model_get( m, it, 1, &x, -1 );
		if( x == s )
			return( TRUE );
	}
	while( gtk_tree_model_iter_next( m, it ) );
	return( FALSE );
}

static void
vp_set_poster( img_window_struct *img, slide_struct *s )
{
	/* the first frame on screen: the end of the part when it plays backwards */
	gdouble      t0 = s->video_reverse ? MAX( s->video_start, s->video_start + img_video_src_len( s ) - 0.05 ) : s->video_start;
	gchar       *poster = ensure_poster( s->video_path, t0, s->video_model );
	GtkTreeIter  it;
	GdkPixbuf   *thumb = NULL;

	if( ! poster )
		return;
	g_free( s->o_filename ); g_free( s->p_filename );
	s->o_filename = g_strdup( poster );
	s->p_filename = poster;
	if( vp_find_iter( img, s, &it ) &&
		img_scale_image( s->p_filename, img->video_ratio, 88, 0, img->distort_images,
						 img->background_color, &thumb, NULL ) )
	{
		gtk_list_store_set( img->thumbnail_model, &it, 0, thumb, -1 );
		g_object_unref( thumb );
	}
	if( s == img->current_slide )
		vp_reload_current( img );
}

/* Ranges of the three spins follow the clip and the trim */
static void
vp_ranges( slide_struct *s )
{
	gdouble end = s->video_start + img_video_src_len( s );

	gtk_spin_button_set_range( GTK_SPIN_BUTTON( vp_start ), 0, MAX( 0, s->video_len - MIN_CLIP ) );
	gtk_spin_button_set_range( GTK_SPIN_BUTTON( vp_end ), MIN_CLIP, MAX( MIN_CLIP, s->video_len ) );
	gtk_spin_button_set_value( GTK_SPIN_BUTTON( vp_start ), s->video_start );
	gtk_spin_button_set_value( GTK_SPIN_BUTTON( vp_end ), MIN( end, s->video_len ) );
	gtk_spin_button_set_range( GTK_SPIN_BUTTON( vp_split ), MIN_CLIP, MAX( MIN_CLIP, s->duration - MIN_CLIP ) );
	gtk_spin_button_set_value( GTK_SPIN_BUTTON( vp_split ), CLAMP( s->duration / 2, MIN_CLIP, MAX( MIN_CLIP, s->duration - MIN_CLIP ) ) );
	/* a part that repeats has no single place to cut */
	gtk_widget_set_sensitive( vp_split_btn, s->duration >= 2 * MIN_CLIP && img_video_passes( s ) == 1 );
	gtk_widget_set_sensitive( vp_split, img_video_passes( s ) == 1 );
}

static void
vp_apply_duration( img_window_struct *img, slide_struct *s )
{
	img_update_stop_display( img, FALSE );
	if( ! img->total_dur_id )
		img->total_dur_id = g_idle_add( (GSourceFunc)img_set_total_slideshow_duration, img );
	img_sync_timings( s, img );
}

static void
vp_trim_changed( GtkSpinButton *sp, img_window_struct *img )
{
	slide_struct *s = img->current_slide;
	gdouble       a, b;

	if( ! vp_updating && img->preview_is_running )
	{
		/* pausing refreshes the panel: keep what was just typed */
		a = gtk_spin_button_get_value( GTK_SPIN_BUTTON( vp_start ) );
		b = gtk_spin_button_get_value( GTK_SPIN_BUTTON( vp_end ) );
		img_preview_pause_for_edit( img );
		vp_updating = TRUE;
		gtk_spin_button_set_value( GTK_SPIN_BUTTON( vp_start ), a );
		gtk_spin_button_set_value( GTK_SPIN_BUTTON( vp_end ), b );
		vp_updating = FALSE;
		s = img->current_slide;
	}

	if( vp_updating || ! s || ! s->video_path )
		return;
	a = gtk_spin_button_get_value( GTK_SPIN_BUTTON( vp_start ) );
	b = gtk_spin_button_get_value( GTK_SPIN_BUTTON( vp_end ) );
	if( b - a < MIN_CLIP )
	{
		if( (GtkWidget *)sp == vp_start )
			a = MAX( 0, b - MIN_CLIP );
		else
			b = MIN( s->video_len, a + MIN_CLIP );
	}
	if( fabs( a - s->video_start ) > 0.0005 )
	{
		s->video_start = a;
		vp_set_poster( img, s );
	}
	s->duration = floor( img_video_out_len( s, b - a ) * 100 + 0.5 ) / 100;
	if( s->duration < MIN_CLIP )
		s->duration = MIN_CLIP;
	img_video_rev_request( img, s );
	vp_updating = TRUE;
	vp_ranges( s );
	vp_updating = FALSE;
	vp_apply_duration( img, s );
	vp_redraw( img );
}

gboolean
img_video_split_at( img_window_struct *img, slide_struct *s, gdouble t )
{
	slide_struct *n;
	GtkTreeIter   it, nit;
	GdkPixbuf    *thumb = NULL;
	gchar        *poster;
	gint          pos = -1;

	if( ! s || ! s->video_path || ! vp_find_iter( img, s, &it ) )
		return( FALSE );
	if( t < MIN_CLIP || s->duration - t < MIN_CLIP )
		return( FALSE );
	/* a repeating part has no single place to cut; nor does a frozen frame */
	if( img_video_passes( s ) > 1 )
	{
		img_message( img, TRUE, _("A clip that repeats or plays as a boomerang can't be split. Set Play to 1 time and turn off Boomerang first.\n") );
		return( FALSE );
	}
	if( t <= s->video_hold0 + 0.1 || t >= s->duration - s->video_hold1 - 0.1 )
	{
		img_message( img, TRUE, _("The cut falls on a frozen frame: cut where the clip moves.\n") );
		return( FALSE );
	}

	n = img_create_new_slide();
	n->video_path = g_strdup( s->video_path );
	{
		/* seconds of the file before the cut */
		gdouble off = ( t - s->video_hold0 ) * img_video_speed( s ), src = img_video_src_len( s );

		if( s->video_reverse )
		{
			/* backwards: the first part is the end of the file's part */
			n->video_start = s->video_start;
			s->video_start = s->video_start + MAX( 0, src - off );
		}
		else
			n->video_start = s->video_start + off;
	}
	n->video_speed = s->video_speed;
	n->video_raw_pitch = s->video_raw_pitch;
	n->video_reverse = s->video_reverse;
	n->video_hold1 = s->video_hold1;     /* the frozen end goes with the second part */
	s->video_hold1 = 0;
	n->video_len = s->video_len;
	n->video_w = s->video_w;
	n->video_h = s->video_h;
	n->video_has_audio = s->video_has_audio;
	n->video_keep_audio = s->video_keep_audio;
	n->video_vol = s->video_vol;
	n->video_music = s->video_music;
	n->video_db = s->video_db;
	n->video_norm = s->video_norm;
	n->video_fx = s->video_fx;
	n->video_fout = s->video_fout;
	s->video_fout = 0;
	n->video_model = s->video_model;
	/* the lower third is a title layer of the first part: the new part has none */
	n->video_lower1 = NULL;
	n->video_lower2 = NULL;
	n->video_mark = NULL;
	n->duration = floor( ( s->duration - t ) * 100 + 0.5 ) / 100;
	poster = ensure_poster( n->video_path, n->video_reverse ? n->video_start + img_video_src_len( n ) - 0.05 : n->video_start, n->video_model );
	if( ! poster || ! gdk_pixbuf_get_file_info( poster, NULL, NULL ) )
	{
		g_free( poster );
		img_free_slide_struct( n );
		g_slice_free( slide_struct, n );
		return( FALSE );
	}
	img_set_slide_file_info( n, poster );
	g_free( poster );
	if( ! img_scale_image( n->p_filename, img->video_ratio, 88, 0, img->distort_images,
						   img->background_color, &thumb, NULL ) )
	{
		img_free_slide_struct( n );
		g_slice_free( slide_struct, n );
		return( FALSE );
	}
	s->duration = floor( t * 100 + 0.5 ) / 100;
	if( s->video_reverse )
		vp_set_poster( img, s );
	img_video_rev_request( img, s );
	img_video_rev_request( img, n );

	{
		GtkTreePath *tp = gtk_tree_model_get_path( GTK_TREE_MODEL( img->thumbnail_model ), &it );
		pos = gtk_tree_path_get_indices( tp )[0];
		gtk_tree_path_free( tp );
	}
	gtk_list_store_insert_after( img->thumbnail_model, &nit, &it );
	gtk_list_store_set( img->thumbnail_model, &nit, 0, thumb, 1, n, 2, NULL, 3, FALSE, -1 );
	g_object_unref( thumb );
	img->slides_nr++;

	vp_updating = TRUE;
	vp_ranges( s );
	vp_updating = FALSE;
	vp_apply_duration( img, s );
	img_set_total_slideshow_duration( img );
	img_set_statusbar_message( img, 0 );
	img_taint_project( img );
	img_select_nth_slide( img, pos + 1 );
	return( TRUE );
}

/* Trims a clip from the timeline (slip, roll): @start into the file and
 * @dur seconds long. The poster (thumbnail) is only rebuilt when @poster is
 * TRUE, so a drag stays smooth and the frame is extracted once at the end. */
void
img_video_set_trim( img_window_struct *img, slide_struct *s, gdouble start, gdouble dur, gboolean poster )
{
	if( ! s || ! s->video_path )
		return;
	start = CLAMP( start, 0, MAX( 0, s->video_len - MIN_CLIP ) );
	/* @dur is the length on the timeline: the part of the file follows it */
	dur = CLAMP( dur, MIN( MIN_CLIP, img_video_out_len( s, MIN_CLIP ) ), MAX( MIN_CLIP, img_video_max_out( s, start ) ) );
	s->video_start = start;
	s->duration = floor( dur * 100 + 0.5 ) / 100;
	if( poster )
	{
		vp_set_poster( img, s );
		img_video_rev_request( img, s );
	}
	if( s == img->current_slide && vp_start )
	{
		vp_updating = TRUE;
		vp_ranges( s );
		vp_updating = FALSE;
	}
	if( ! img->total_dur_id )
		img->total_dur_id = g_idle_add( (GSourceFunc)img_set_total_slideshow_duration, img );
	img_taint_project( img );
}

/* Speed, freeze, repeat, reverse, boomerang: the part of the file stays the
 * same and the slide gets longer or shorter on the timeline */
static void
vp_fx_changed( GtkWidget *w, img_window_struct *img )
{
	slide_struct *s = img->current_slide;
	gdouble       src;
	gboolean      rev0, boom0;

	if( ! vp_updating && img->preview_is_running )
	{
		/* pausing refreshes the panel: keep what was just changed */
		gdouble  sp = gtk_spin_button_get_value( GTK_SPIN_BUTTON( vp_speed ) );
		gdouble  h0 = gtk_spin_button_get_value( GTK_SPIN_BUTTON( vp_hold0 ) );
		gdouble  h1 = gtk_spin_button_get_value( GTK_SPIN_BUTTON( vp_hold1 ) );
		gdouble  lo = gtk_spin_button_get_value( GTK_SPIN_BUTTON( vp_loops ) );
		gboolean pi = gtk_check_button_get_active( GTK_CHECK_BUTTON( vp_pitch ) );
		gboolean rv = gtk_check_button_get_active( GTK_CHECK_BUTTON( vp_rev ) );
		gboolean bm = gtk_check_button_get_active( GTK_CHECK_BUTTON( vp_boom ) );

		img_preview_pause_for_edit( img );
		vp_updating = TRUE;
		gtk_spin_button_set_value( GTK_SPIN_BUTTON( vp_speed ), sp );
		gtk_spin_button_set_value( GTK_SPIN_BUTTON( vp_hold0 ), h0 );
		gtk_spin_button_set_value( GTK_SPIN_BUTTON( vp_hold1 ), h1 );
		gtk_spin_button_set_value( GTK_SPIN_BUTTON( vp_loops ), lo );
		gtk_check_button_set_active( GTK_CHECK_BUTTON( vp_pitch ), pi );
		gtk_check_button_set_active( GTK_CHECK_BUTTON( vp_rev ), rv );
		gtk_check_button_set_active( GTK_CHECK_BUTTON( vp_boom ), bm );
		vp_updating = FALSE;
		s = img->current_slide;
	}

	(void)w;
	if( vp_updating || ! s || ! s->video_path )
		return;
	src = img_video_src_len( s );
	rev0 = s->video_reverse;
	boom0 = s->video_boom;
	s->video_speed = gtk_spin_button_get_value( GTK_SPIN_BUTTON( vp_speed ) ) / 100.0;
	if( fabs( s->video_speed - 1.0 ) < 0.001 )
		s->video_speed = 0;               /* normal: nothing saved */
	s->video_raw_pitch = ! gtk_check_button_get_active( GTK_CHECK_BUTTON( vp_pitch ) );
	s->video_hold0 = gtk_spin_button_get_value( GTK_SPIN_BUTTON( vp_hold0 ) );
	s->video_hold1 = gtk_spin_button_get_value( GTK_SPIN_BUTTON( vp_hold1 ) );
	s->video_loops = gtk_spin_button_get_value_as_int( GTK_SPIN_BUTTON( vp_loops ) );
	if( s->video_loops <= 1 )
		s->video_loops = 0;
	s->video_reverse = gtk_check_button_get_active( GTK_CHECK_BUTTON( vp_rev ) );
	s->video_boom = gtk_check_button_get_active( GTK_CHECK_BUTTON( vp_boom ) );
	s->duration = MAX( MIN_CLIP, floor( img_video_out_len( s, src ) * 100 + 0.5 ) / 100 );
	gtk_widget_set_sensitive( vp_pitch, s->video_has_audio && fabs( img_video_speed( s ) - 1.0 ) > 0.001 );
	if( rev0 != s->video_reverse )
		vp_set_poster( img, s );          /* the first frame changes */
	if( s->video_reverse != rev0 || s->video_boom != boom0 )
		img_video_rev_request( img, s );
	img_video_close();                    /* the next frame comes from the new graph */
	vp_updating = TRUE;
	vp_ranges( s );
	vp_updating = FALSE;
	vp_apply_duration( img, s );
	img_taint_project( img );
	vp_redraw( img );
}

static void
vp_speed_preset( GtkButton *b, img_window_struct *img )
{
	gtk_spin_button_set_value( GTK_SPIN_BUTTON( vp_speed ),
							   GPOINTER_TO_INT( g_object_get_data( G_OBJECT( b ), "pct" ) ) );
	(void)img;
}

static void
vp_split_clicked( GtkButton *b, img_window_struct *img )
{
	gdouble t = gtk_spin_button_get_value( GTK_SPIN_BUTTON( vp_split ) );

	(void)b;
	img_preview_pause_for_edit( img );
	if( img->current_slide )
		img_video_split_at( img, img->current_slide, t );
}

static gboolean
vp_swallow( GtkEventControllerScroll *c, gdouble dx, gdouble dy, gpointer d )
{
	(void)c; (void)dx; (void)dy; (void)d;
	return( TRUE );
}

static GtkWidget *
vp_row( GtkWidget *box, const gchar *label, GtkWidget *w )
{
	GtkWidget *row = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 6 );
	GtkWidget *l = gtk_label_new( label );

	gtk_label_set_xalign( GTK_LABEL( l ), 0 );
	gtk_widget_set_size_request( l, 150, -1 );
	gtk_box_pack_start( GTK_BOX( row ), l, FALSE, FALSE, 0 );
	gtk_widget_set_hexpand( w, TRUE );
	gtk_box_pack_start( GTK_BOX( row ), w, TRUE, TRUE, 0 );
	gtk_box_pack_start( GTK_BOX( box ), row, FALSE, FALSE, 0 );
	return( row );
}

GtkWidget *
img_video_panel_new( img_window_struct *img )
{
	GtkWidget *box = gtk_box_new( GTK_ORIENTATION_VERTICAL, 4 );
	GtkTreeModel *m;
	GtkTreeIter   it;
	gint          i;

	vp_section = box;
	vp_model = _gtk_combo_box_new_text( FALSE );
	m = gtk_combo_box_get_model( GTK_COMBO_BOX( vp_model ) );
	for( i = 0; i < IMG_VMODEL_COUNT; i++ )
	{
		gtk_list_store_append( GTK_LIST_STORE( m ), &it );
		gtk_list_store_set( GTK_LIST_STORE( m ), &it, 0, img_video_model_name( i ), -1 );
	}
	gtk_combo_box_set_active( GTK_COMBO_BOX( vp_model ), 0 );
	g_signal_connect( vp_model, "changed", G_CALLBACK( vp_model_changed ), img );
	{
		GtkEventController *sc = gtk_event_controller_scroll_new( GTK_EVENT_CONTROLLER_SCROLL_VERTICAL );
		gtk_event_controller_set_propagation_phase( sc, GTK_PHASE_CAPTURE );
		g_signal_connect( sc, "scroll", G_CALLBACK( vp_swallow ), NULL );
		gtk_widget_add_controller( vp_model, sc );
	}
	vp_row( box, _("Model:"), vp_model );

	vp_start = gtk_spin_button_new_with_range( 0, 3600, 0.1 );
	gtk_spin_button_set_digits( GTK_SPIN_BUTTON( vp_start ), 1 );
	g_signal_connect( vp_start, "value-changed", G_CALLBACK( vp_trim_changed ), img );
	vp_row( box, _("Start (s):"), vp_start );
	vp_end = gtk_spin_button_new_with_range( 0, 3600, 0.1 );
	gtk_spin_button_set_digits( GTK_SPIN_BUTTON( vp_end ), 1 );
	g_signal_connect( vp_end, "value-changed", G_CALLBACK( vp_trim_changed ), img );
	vp_row( box, _("End (s):"), vp_end );
	vp_split = gtk_spin_button_new_with_range( MIN_CLIP, 3600, 0.1 );
	gtk_spin_button_set_digits( GTK_SPIN_BUTTON( vp_split ), 1 );
	gtk_widget_set_tooltip_text( vp_split, _("Seconds from the start of this slide") );
	vp_split_btn = gtk_button_new_with_label( _("Split") );
	gtk_widget_set_tooltip_text( vp_split_btn, _("Cuts the clip in two slides at this moment, so you can put pictures or a different model in between") );
	g_signal_connect( vp_split_btn, "clicked", G_CALLBACK( vp_split_clicked ), img );
	{
		GtkWidget *row = vp_row( box, _("Split at (s):"), vp_split );
		gtk_box_pack_start( GTK_BOX( row ), vp_split_btn, FALSE, FALSE, 0 );
	}

	/* ---- speed and effects ---- */
	{
		GtkWidget *hdr = gtk_label_new( NULL ), *row, *presets;
		const gint pct[] = { 25, 50, 100, 200, 400 };
		const gchar *names[] = { "¼×", "½×", "1×", "2×", "4×" };
		gint k;

		gtk_label_set_markup( GTK_LABEL( hdr ), _("<b>Speed and effects</b>") );
		gtk_label_set_xalign( GTK_LABEL( hdr ), 0 );
		gtk_widget_set_margin_top( hdr, 6 );
		gtk_box_pack_start( GTK_BOX( box ), hdr, FALSE, FALSE, 0 );

		vp_speed = gtk_spin_button_new_with_range( 10, 400, 5 );
		gtk_spin_button_set_digits( GTK_SPIN_BUTTON( vp_speed ), 0 );
		gtk_spin_button_set_value( GTK_SPIN_BUTTON( vp_speed ), 100 );
		gtk_widget_set_tooltip_text( vp_speed, _("100 = as recorded, 50 = slow motion (half speed), 200 = twice as fast. The clip gets longer or shorter on the timeline.") );
		g_signal_connect( vp_speed, "value-changed", G_CALLBACK( vp_fx_changed ), img );
		vp_row( box, _("Speed (%):"), vp_speed );

		presets = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 2 );
		gtk_widget_add_css_class( presets, "linked" );
		for( k = 0; k < 5; k++ )
		{
			GtkWidget *pb = gtk_button_new_with_label( names[k] );
			g_object_set_data( G_OBJECT( pb ), "pct", GINT_TO_POINTER( pct[k] ) );
			gtk_widget_set_hexpand( pb, TRUE );
			g_signal_connect( pb, "clicked", G_CALLBACK( vp_speed_preset ), img );
			gtk_box_pack_start( GTK_BOX( presets ), pb, TRUE, TRUE, 0 );
		}
		row = vp_row( box, "", presets );
		(void)row;

		vp_pitch = gtk_check_button_new_with_label( _("Keep the pitch of voices") );
		gtk_check_button_set_active( GTK_CHECK_BUTTON( vp_pitch ), TRUE );
		gtk_widget_set_tooltip_text( vp_pitch, _("On: voices keep their tone when the speed changes. Off: slower sounds deeper and faster sounds higher, like an old tape.") );
		g_signal_connect( vp_pitch, "toggled", G_CALLBACK( vp_fx_changed ), img );
		gtk_box_pack_start( GTK_BOX( box ), vp_pitch, FALSE, FALSE, 0 );

		vp_hold0 = gtk_spin_button_new_with_range( 0, 30, 0.1 );
		gtk_spin_button_set_digits( GTK_SPIN_BUTTON( vp_hold0 ), 1 );
		gtk_widget_set_tooltip_text( vp_hold0, _("Holds the first frame still for these seconds before the clip moves") );
		g_signal_connect( vp_hold0, "value-changed", G_CALLBACK( vp_fx_changed ), img );
		vp_row( box, _("Freeze at start (s):"), vp_hold0 );

		vp_hold1 = gtk_spin_button_new_with_range( 0, 30, 0.1 );
		gtk_spin_button_set_digits( GTK_SPIN_BUTTON( vp_hold1 ), 1 );
		gtk_widget_set_tooltip_text( vp_hold1, _("Holds the last frame still for these seconds. To freeze in the middle, split the clip there first.") );
		g_signal_connect( vp_hold1, "value-changed", G_CALLBACK( vp_fx_changed ), img );
		vp_row( box, _("Freeze at end (s):"), vp_hold1 );

		vp_loops = gtk_spin_button_new_with_range( 1, 20, 1 );
		gtk_widget_set_tooltip_text( vp_loops, _("Plays the part of the clip again and again, one right after the other") );
		g_signal_connect( vp_loops, "value-changed", G_CALLBACK( vp_fx_changed ), img );
		vp_row( box, _("Play (times):"), vp_loops );

		vp_rev = gtk_check_button_new_with_label( _("Play backwards") );
		gtk_widget_set_tooltip_text( vp_rev, _("Photeko prepares a reversed copy in the background; until it is ready the preview plays forward") );
		g_signal_connect( vp_rev, "toggled", G_CALLBACK( vp_fx_changed ), img );
		gtk_box_pack_start( GTK_BOX( box ), vp_rev, FALSE, FALSE, 0 );

		vp_boom = gtk_check_button_new_with_label( _("Boomerang (forward, then back)") );
		gtk_widget_set_tooltip_text( vp_boom, _("Plays the part forward and then backwards, like the boomerang of phone cameras. Combine it with Play (times) to repeat.") );
		g_signal_connect( vp_boom, "toggled", G_CALLBACK( vp_fx_changed ), img );
		gtk_box_pack_start( GTK_BOX( box ), vp_boom, FALSE, FALSE, 0 );
	}

	vp_keep = gtk_check_button_new_with_label( _("Use the clip's own sound") );
	g_signal_connect( vp_keep, "toggled", G_CALLBACK( vp_keep_toggled ), img );
	gtk_box_pack_start( GTK_BOX( box ), vp_keep, FALSE, FALSE, 0 );
	gtk_widget_set_tooltip_text( vp_keep, _("Plays the sound recorded with the clip, in the preview and in the exported video") );

	vp_vol = gtk_scale_new_with_range( GTK_ORIENTATION_HORIZONTAL, 0, 200, 5 );
	gtk_scale_set_digits( GTK_SCALE( vp_vol ), 0 );
	gtk_range_set_value( GTK_RANGE( vp_vol ), 100 );
	g_signal_connect( vp_vol, "value-changed", G_CALLBACK( vp_vol_changed ), img );
	{
		GtkEventController *sc = gtk_event_controller_scroll_new( GTK_EVENT_CONTROLLER_SCROLL_VERTICAL );
		gtk_event_controller_set_propagation_phase( sc, GTK_PHASE_CAPTURE );
		g_signal_connect( sc, "scroll", G_CALLBACK( vp_swallow ), NULL );
		gtk_widget_add_controller( vp_vol, sc );
	}
	vp_row( box, _("Clip volume (%):"), vp_vol );

	vp_music = gtk_scale_new_with_range( GTK_ORIENTATION_HORIZONTAL, 0, 100, 5 );
	gtk_scale_set_digits( GTK_SCALE( vp_music ), 0 );
	gtk_range_set_value( GTK_RANGE( vp_music ), 20 );
	gtk_widget_set_tooltip_text( vp_music, _("How loud the background music stays while this clip plays. 0 = silent music, 100 = no lowering.") );
	g_signal_connect( vp_music, "value-changed", G_CALLBACK( vp_music_changed ), img );
	{
		GtkEventController *sc = gtk_event_controller_scroll_new( GTK_EVENT_CONTROLLER_SCROLL_VERTICAL );
		gtk_event_controller_set_propagation_phase( sc, GTK_PHASE_CAPTURE );
		g_signal_connect( sc, "scroll", G_CALLBACK( vp_swallow ), NULL );
		gtk_widget_add_controller( vp_music, sc );
	}
	vp_row( box, _("Music (%):"), vp_music );
	gtk_widget_set_visible( gtk_widget_get_parent( vp_music ), FALSE );

	vp_l1 = gtk_entry_new();
	g_signal_connect( vp_l1, "changed", G_CALLBACK( vp_text_changed ), img );
	vp_row( box, _("Name:"), vp_l1 );
	vp_l2 = gtk_entry_new();
	g_signal_connect( vp_l2, "changed", G_CALLBACK( vp_text_changed ), img );
	vp_row( box, _("Subtitle:"), vp_l2 );
	vp_mark = gtk_entry_new();
	gtk_widget_set_tooltip_text( vp_mark, _("Shown in the top right corner. Use ; for a new line.") );
	g_signal_connect( vp_mark, "changed", G_CALLBACK( vp_text_changed ), img );
	vp_row( box, _("Corner mark:"), vp_mark );

	return( box );
}

/* The whole section is only shown while a clip slide is selected */
GtkWidget *img_video_section = NULL;

void
img_video_ui_update( img_window_struct *img )
{
	slide_struct *s = img->current_slide;
	gboolean      on = s && s->video_path;

	if( ! vp_section )
		return;
	if( img_video_section )
		gtk_widget_set_visible( img_video_section, on );
	if( ! on )
		return;
	vp_updating = TRUE;
	gtk_combo_box_set_active( GTK_COMBO_BOX( vp_model ), CLAMP( s->video_model, 0, IMG_VMODEL_COUNT - 1 ) );
	gtk_widget_set_sensitive( vp_keep, s->video_has_audio );
	gtk_check_button_set_active( GTK_CHECK_BUTTON( vp_keep ), s->video_has_audio && s->video_keep_audio );
	gtk_widget_set_sensitive( vp_vol, s->video_has_audio && s->video_keep_audio );
	gtk_range_set_value( GTK_RANGE( vp_vol ), s->video_vol * 100 );
	gtk_range_set_value( GTK_RANGE( vp_music ), s->video_music * 100 );
	gtk_widget_set_sensitive( vp_music, s->video_has_audio && s->video_keep_audio );
	vp_ranges( s );
	gtk_spin_button_set_value( GTK_SPIN_BUTTON( vp_speed ), floor( img_video_speed( s ) * 100 + 0.5 ) );
	gtk_check_button_set_active( GTK_CHECK_BUTTON( vp_pitch ), ! s->video_raw_pitch );
	gtk_widget_set_sensitive( vp_pitch, s->video_has_audio && fabs( img_video_speed( s ) - 1.0 ) > 0.001 );
	gtk_spin_button_set_value( GTK_SPIN_BUTTON( vp_hold0 ), s->video_hold0 );
	gtk_spin_button_set_value( GTK_SPIN_BUTTON( vp_hold1 ), s->video_hold1 );
	gtk_spin_button_set_value( GTK_SPIN_BUTTON( vp_loops ), MAX( 1, s->video_loops ) );
	gtk_check_button_set_active( GTK_CHECK_BUTTON( vp_rev ), s->video_reverse );
	gtk_check_button_set_active( GTK_CHECK_BUTTON( vp_boom ), s->video_boom );
	gtk_editable_set_text( GTK_EDITABLE( vp_l1 ), s->video_lower1 ? s->video_lower1 : "" );
	gtk_editable_set_text( GTK_EDITABLE( vp_l2 ), s->video_lower2 ? s->video_lower2 : "" );
	gtk_editable_set_text( GTK_EDITABLE( vp_mark ), s->video_mark ? s->video_mark : "" );
	vp_updating = FALSE;
}
