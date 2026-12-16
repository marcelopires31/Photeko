/*
 * Photeko - automatic background blur. See blur.h
 */
#include <string.h>
#include <glib/gi18n.h>
#include <glib/gstdio.h>
#include "blur.h"
#include "support.h"
#include "callbacks.h"
#include "gtk4-compat.h"

GtkWidget *img_blur_section = NULL;

static GtkWidget *bl_check, *bl_scale, *bl_status;
static gboolean   bl_updating = FALSE, bl_busy = FALSE;
static guint      bl_timer = 0;

static gchar *
python_path( void )
{
	gchar *p = g_build_filename( g_get_home_dir(), ".local", "share", "photeko", "venv", "bin", "python", NULL );
	if( g_file_test( p, G_FILE_TEST_IS_EXECUTABLE ) )
		return( p );
	g_free( p );
	return( NULL );
}

static gchar *
helper_path( void )
{
	gchar *p = g_build_filename( DATADIR, "photeko", "photeko-blur.py", NULL );
	if( g_file_test( p, G_FILE_TEST_EXISTS ) )
		return( p );
	g_free( p );
	return( NULL );
}

static gchar *
out_name( const gchar *src, gint level )
{
	GStatBuf st;
	gchar   *key, *md5, *dir, *file, *full;

	memset( &st, 0, sizeof( st ) );
	g_stat( src, &st );
	key = g_strdup_printf( "%s|%ld|%d", src, (long)st.st_mtime, level );
	md5 = g_compute_checksum_for_string( G_CHECKSUM_MD5, key, -1 );
	dir = g_build_filename( g_get_user_cache_dir(), "photeko", "blur", NULL );
	g_mkdir_with_parents( dir, 0755 );
	file = g_strdup_printf( "%s.jpg", md5 );
	full = g_build_filename( dir, file, NULL );
	g_free( key ); g_free( md5 ); g_free( dir ); g_free( file );
	return( full );
}

static const gchar *
model_dir( void )
{
	static gchar *d = NULL;
	if( ! d )
		d = g_build_filename( g_get_home_dir(), ".local", "share", "photeko", "models", NULL );
	return( d );
}

/* Runs the helper. Returns 0 on success, otherwise its exit code (or -1). */
static void
build_argv( const gchar *py, const gchar *helper, const gchar *src, const gchar *out,
			const gchar *lv, gchar **argv )
{
	argv[0] = (gchar *)py;     argv[1] = (gchar *)helper;
	argv[2] = (gchar *)src;    argv[3] = (gchar *)out;
	argv[4] = (gchar *)lv;     argv[5] = (gchar *)model_dir();
	argv[6] = NULL;
}

static void
set_picture( slide_struct *s, const gchar *out, gint level )
{
	if( ! s->blur_src )
		s->blur_src = s->p_filename;       /* the picture before the blur */
	else
		g_free( s->p_filename );           /* the previous blur result */
	s->p_filename = g_strdup( out );
	s->blur_level = level;
}

void
img_blur_undo( slide_struct *s )
{
	if( ! s || ! s->blur_src )
		return;
	g_free( s->p_filename );
	s->p_filename = s->blur_src;
	s->blur_src = NULL;
	s->blur_level = 0;
}

void
img_blur_restore( slide_struct *s, gint level )
{
	gchar *py = python_path(), *helper = helper_path();
	gchar *src, *out, lv[16];
	gchar *argv[7];

	if( ! s || ! s->p_filename || level <= 0 )
		return;
	src = s->blur_src ? s->blur_src : s->p_filename;
	out = out_name( src, level );
	if( ! g_file_test( out, G_FILE_TEST_EXISTS ) && py && helper )
	{
		gint st = 0;
		g_snprintf( lv, sizeof( lv ), "%d", level );
		build_argv( py, helper, src, out, lv, argv );
		g_spawn_sync( NULL, argv, NULL, G_SPAWN_STDERR_TO_DEV_NULL, NULL, NULL, NULL, NULL, &st, NULL );
	}
	if( g_file_test( out, G_FILE_TEST_EXISTS ) )
		set_picture( s, out, level );
	g_free( out ); g_free( py ); g_free( helper );
}

/* ---- applying from the panel -------------------------------------------- */

typedef struct
{
	img_window_struct *img;
	slide_struct      *slide;
	gchar             *out;
	gint               level;
} Job;

static gboolean
slide_iter( img_window_struct *img, slide_struct *s, GtkTreeIter *it )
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

/* New picture on screen and in the thumbnail */
static void
refresh( img_window_struct *img, slide_struct *s )
{
	GtkTreeIter it;
	GdkPixbuf  *thumb = NULL;

	if( slide_iter( img, s, &it ) &&
		img_scale_image( s->p_filename, img->video_ratio, 88, 0, img->distort_images,
						 img->background_color, &thumb, NULL ) )
	{
		gtk_list_store_set( img->thumbnail_model, &it, 0, thumb, -1 );
		g_object_unref( thumb );
	}
	if( s == img->current_slide )
	{
		if( img->current_image )
			cairo_surface_destroy( img->current_image );
		img->current_image = NULL;
		img_scale_image( s->p_filename, img->video_ratio, 0, img->video_size[1], img->distort_images,
						 img->background_color, NULL, &img->current_image );
		gtk_widget_queue_draw( img->image_area );
	}
	img_taint_project( img );
}

static void
set_busy( gboolean busy, const gchar *text )
{
	bl_busy = busy;
	gtk_widget_set_sensitive( bl_check, ! busy );
	gtk_widget_set_sensitive( bl_scale, ! busy );
	gtk_label_set_text( GTK_LABEL( bl_status ), text ? text : "" );
}

static void
job_done( GObject *src, GAsyncResult *res, gpointer data )
{
	Job      *j = data;
	GSubprocess *p = G_SUBPROCESS( src );
	GtkTreeIter it;
	gboolean  ok = g_subprocess_wait_finish( p, res, NULL ) && g_subprocess_get_if_exited( p ) &&
				   g_subprocess_get_exit_status( p ) == 0 && g_file_test( j->out, G_FILE_TEST_EXISTS );
	gint      code = g_subprocess_get_if_exited( p ) ? g_subprocess_get_exit_status( p ) : -1;

	if( slide_iter( j->img, j->slide, &it ) )
	{
		if( ok )
		{
			set_picture( j->slide, j->out, j->level );
			refresh( j->img, j->slide );
			set_busy( FALSE, _("Done.") );
		}
		else
			set_busy( FALSE, code == 3 ? _("The model could not be downloaded (internet?).")
									   : _("The blur failed. See Messages.") );
	}
	else
		bl_busy = FALSE;
	img_blur_ui_update( j->img );
	g_object_unref( p );
	g_free( j->out );
	g_free( j );
}

static void
apply( img_window_struct *img, gint level )
{
	slide_struct *s = img->current_slide;
	gchar        *py, *helper, *src, *out, lv[16];
	gchar        *argv[7];
	GSubprocess  *p;
	GError       *err = NULL;
	Job          *j;

	if( ! s || ! s->o_filename || s->video_path || bl_busy || img->preview_is_running )
		return;
	py = python_path();
	helper = helper_path();
	if( ! py || ! helper )
	{
		GtkWidget *d = gtk_message_dialog_new( GTK_WINDOW( img->photeko_window ), GTK_DIALOG_MODAL,
			GTK_MESSAGE_INFO, GTK_BUTTONS_OK,
			"%s", _("The automatic blur needs a one-time setup (internet, about 200 MB).\n\n"
					"Close Photeko, open a terminal and run:\n\n    photeko-setup-blur\n\nThen open Photeko again."));
		gtk_dialog_run( GTK_DIALOG( d ) );
		gtk_widget_destroy( d );
		bl_updating = TRUE;
		gtk_check_button_set_active( GTK_CHECK_BUTTON( bl_check ), s->blur_level > 0 );
		bl_updating = FALSE;
		g_free( py ); g_free( helper );
		return;
	}
	src = s->blur_src ? s->blur_src : s->p_filename;
	out = out_name( src, level );
	g_snprintf( lv, sizeof( lv ), "%d", level );

	j = g_new0( Job, 1 );
	j->img = img; j->slide = s; j->out = out; j->level = level;
	if( g_file_test( out, G_FILE_TEST_EXISTS ) )
	{
		set_picture( s, out, level );
		refresh( img, s );
		g_free( out ); g_free( j ); g_free( py ); g_free( helper );
		return;
	}
	build_argv( py, helper, src, out, lv, argv );
	p = g_subprocess_newv( (const gchar * const *)argv, G_SUBPROCESS_FLAGS_STDERR_SILENCE, &err );
	g_free( py ); g_free( helper );
	if( ! p )
	{
		if( err ) g_error_free( err );
		g_free( j->out ); g_free( j );
		return;
	}
	set_busy( TRUE, _("Working... (a few seconds, the first time takes longer)") );
	g_subprocess_wait_async( p, NULL, job_done, j );
}

static gboolean
timer_cb( gpointer data )
{
	img_window_struct *img = data;
	bl_timer = 0;
	if( gtk_check_button_get_active( GTK_CHECK_BUTTON( bl_check ) ) )
		apply( img, (gint)gtk_range_get_value( GTK_RANGE( bl_scale ) ) );
	return( G_SOURCE_REMOVE );
}

static void
check_toggled( GtkCheckButton *b, img_window_struct *img )
{
	slide_struct *s = img->current_slide;

	if( bl_updating || ! s || bl_busy )
		return;
	if( gtk_check_button_get_active( b ) )
		apply( img, (gint)gtk_range_get_value( GTK_RANGE( bl_scale ) ) );
	else if( s->blur_src )
	{
		img_blur_undo( s );
		refresh( img, s );
		set_busy( FALSE, "" );
	}
}

static void
scale_changed( GtkRange *r, img_window_struct *img )
{
	(void)r;
	if( bl_updating || bl_busy || ! gtk_check_button_get_active( GTK_CHECK_BUTTON( bl_check ) ) )
		return;
	if( bl_timer )
		g_source_remove( bl_timer );
	bl_timer = g_timeout_add( 700, timer_cb, img );
}

static gboolean
swallow( GtkEventControllerScroll *c, gdouble dx, gdouble dy, gpointer d )
{
	(void)c; (void)dx; (void)dy; (void)d;
	return( TRUE );
}

GtkWidget *
img_blur_panel_new( img_window_struct *img )
{
	GtkWidget *box = gtk_box_new( GTK_ORIENTATION_VERTICAL, 4 );
	GtkWidget *row, *lb;
	GtkEventController *sc;

	bl_check = gtk_check_button_new_with_label( _("Blur the background (people stay sharp)") );
	gtk_widget_set_tooltip_text( bl_check, _("Like the portrait mode of a phone: finds the people in the picture and blurs everything else.") );
	g_signal_connect( bl_check, "toggled", G_CALLBACK( check_toggled ), img );
	gtk_box_pack_start( GTK_BOX( box ), bl_check, FALSE, FALSE, 0 );

	row = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 6 );
	lb = gtk_label_new( _("Strength:") );
	gtk_label_set_xalign( GTK_LABEL( lb ), 0 );
	gtk_widget_set_size_request( lb, 78, -1 );
	bl_scale = gtk_scale_new_with_range( GTK_ORIENTATION_HORIZONTAL, 1, 100, 1 );
	gtk_scale_set_digits( GTK_SCALE( bl_scale ), 0 );
	gtk_range_set_value( GTK_RANGE( bl_scale ), 60 );
	gtk_widget_set_hexpand( bl_scale, TRUE );
	g_signal_connect( bl_scale, "value-changed", G_CALLBACK( scale_changed ), img );
	sc = gtk_event_controller_scroll_new( GTK_EVENT_CONTROLLER_SCROLL_VERTICAL );
	gtk_event_controller_set_propagation_phase( sc, GTK_PHASE_CAPTURE );
	g_signal_connect( sc, "scroll", G_CALLBACK( swallow ), NULL );
	gtk_widget_add_controller( bl_scale, sc );
	gtk_box_pack_start( GTK_BOX( row ), lb, FALSE, FALSE, 0 );
	gtk_box_pack_start( GTK_BOX( row ), bl_scale, TRUE, TRUE, 0 );
	gtk_box_pack_start( GTK_BOX( box ), row, FALSE, FALSE, 0 );

	bl_status = gtk_label_new( "" );
	gtk_label_set_xalign( GTK_LABEL( bl_status ), 0 );
	gtk_label_set_wrap( GTK_LABEL( bl_status ), TRUE );
	gtk_widget_set_opacity( bl_status, 0.75 );
	gtk_box_pack_start( GTK_BOX( box ), bl_status, FALSE, FALSE, 0 );
	return( box );
}

void
img_blur_ui_update( img_window_struct *img )
{
	slide_struct *s = img->current_slide;
	gboolean      on = s && s->o_filename && ! s->video_path;

	if( ! img_blur_section )
		return;
	gtk_widget_set_visible( img_blur_section, on );
	if( ! on )
		return;
	bl_updating = TRUE;
	gtk_check_button_set_active( GTK_CHECK_BUTTON( bl_check ), s->blur_level > 0 );
	if( s->blur_level > 0 )
		gtk_range_set_value( GTK_RANGE( bl_scale ), s->blur_level );
	bl_updating = FALSE;
	gtk_widget_set_sensitive( bl_check, ! bl_busy );
	gtk_widget_set_sensitive( bl_scale, ! bl_busy );
}
