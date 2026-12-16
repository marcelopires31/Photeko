/*
 * Photeko - undo and redo.
 *
 * The history is a list of snapshots of the whole project, each one a normal
 * project file in the temporary folder. A snapshot is taken shortly after the
 * last change (so dragging a slider makes a single step). Undo and redo load
 * the previous or next snapshot.
 */
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <glib/gi18n.h>
#include <glib/gstdio.h>
#include "undo.h"
#include "callbacks.h"
#include "support.h"
#include "slideshow_project.h"

#define MAX_STATES 60
#define EMPTY_MARK "PHOTEKO-EMPTY"

typedef struct { gchar *path; gint sel; } State;

static GArray  *states = NULL;     /* of State */
static gint     cur = -1;
static gint     saved = -1;
static guint    timer = 0;
static gboolean busy = FALSE;
static gint     counter = 0;
static GtkWidget *undo_item = NULL, *redo_item = NULL;

static void
state_free( State *s )
{
	if( s->path )
	{
		g_remove( s->path );
		g_free( s->path );
	}
}

static void
clear_all( void )
{
	guint i;

	if( timer )
		g_source_remove( timer );
	timer = 0;
	if( states )
	{
		for( i = 0; i < states->len; i++ )
			state_free( &g_array_index( states, State, i ) );
		g_array_set_size( states, 0 );
	}
	cur = saved = -1;
}

static gint
selected_index( img_window_struct *img )
{
	GList *l = gtk_icon_view_get_selected_items( GTK_ICON_VIEW( img->thumbnail_iconview ) );
	gint   i = 0;

	if( l )
	{
		gchar *p = gtk_tree_path_to_string( (GtkTreePath *)l->data );
		i = atoi( p );
		g_free( p );
		g_list_free_full( l, (GDestroyNotify)gtk_tree_path_free );
	}
	return( i );
}

static void
update_items( void )
{
	if( undo_item )
		gtk_widget_set_sensitive( undo_item, cur > 0 );
	if( redo_item )
		gtk_widget_set_sensitive( redo_item, states && cur >= 0 && cur < (gint)states->len - 1 );
}

static gboolean
has_slides( img_window_struct *img )
{
	GtkTreeIter it;

	return( gtk_tree_model_get_iter_first( GTK_TREE_MODEL( img->thumbnail_model ), &it ) );
}

/* Writes the current project to a new snapshot file; NULL if it cannot */
static gchar *
write_snapshot( img_window_struct *img )
{
	gchar   *path = g_strdup_printf( "%s/photeko_undo_%d_%d.photeko", g_get_tmp_dir(), (int)getpid(), counter++ );
	gchar   *old_name = g_strdup( img->project_filename );
	gboolean old_mod = img->project_is_modified;

	if( ! has_slides( img ) )
		g_file_set_contents( path, EMPTY_MARK, -1, NULL );
	else
	{
		img_save_slideshow( img, path, FALSE );
		/* saving a snapshot must not change the name of the project */
		g_free( img->project_filename );
		img->project_filename = old_name;
		old_name = NULL;
		img->project_is_modified = old_mod;
		img_refresh_window_title( img );
	}
	g_free( old_name );
	if( ! g_file_test( path, G_FILE_TEST_EXISTS ) )
	{
		g_free( path );
		return( NULL );
	}
	return( path );
}

static void
take( img_window_struct *img )
{
	gchar *path, *a = NULL, *b = NULL;
	State  s;
	gboolean same = FALSE;

	if( busy || img->preview_is_running )
		return;
	if( ! states )
		states = g_array_new( FALSE, TRUE, sizeof( State ) );
	path = write_snapshot( img );
	if( ! path )
		return;
	if( cur >= 0 && g_file_get_contents( path, &a, NULL, NULL ) &&
		g_file_get_contents( g_array_index( states, State, cur ).path, &b, NULL, NULL ) )
		same = ! g_strcmp0( a, b );
	g_free( a ); g_free( b );
	if( same )
	{
		g_remove( path );
		g_free( path );
		return;
	}
	/* a new change drops the steps that could be redone */
	while( cur >= 0 && (gint)states->len > cur + 1 )
	{
		state_free( &g_array_index( states, State, states->len - 1 ) );
		g_array_set_size( states, states->len - 1 );
	}
	if( saved > cur )
		saved = -1;
	s.path = path;
	s.sel = selected_index( img );
	g_array_append_val( states, s );
	cur = (gint)states->len - 1;
	if( (gint)states->len > MAX_STATES )
	{
		state_free( &g_array_index( states, State, 0 ) );
		g_array_remove_index( states, 0 );
		cur--;
		saved = saved > 0 ? saved - 1 : -1;
	}
	update_items();
}

static gboolean
timer_cb( gpointer d )
{
	timer = 0;
	take( (img_window_struct *)d );
	return( G_SOURCE_REMOVE );
}

void
img_undo_note_change( img_window_struct *img )
{
	if( busy )
		return;
	if( timer )
		g_source_remove( timer );
	timer = g_timeout_add( 500, timer_cb, img );
}

void
img_undo_reset( img_window_struct *img )
{
	if( busy )
		return;
	img_autosave_clear();
	clear_all();
	take( img );
	saved = cur;
	update_items();
}

void
img_undo_mark_saved( img_window_struct *img )
{
	img_autosave_clear();
	if( timer )
	{
		g_source_remove( timer );
		timer = 0;
		take( img );
	}
	saved = cur;
}

static void
restore( img_window_struct *img, gint idx )
{
	State *s = &g_array_index( states, State, idx );
	gchar *txt = NULL;
	gint   n;

	gchar *name = g_strdup( img->project_filename ), *dir = g_strdup( img->project_current_dir );

	busy = TRUE;
	img_close_slideshow( NULL, img );
	/* closing forgets the project's file: an undo is still the same project */
	g_free( img->project_filename );
	img->project_filename = name;
	g_free( img->project_current_dir );
	img->project_current_dir = dir;
	if( g_file_get_contents( s->path, &txt, NULL, NULL ) && g_strcmp0( txt, EMPTY_MARK ) )
	{
		img_append_slides_from( img, s->path );
		n = gtk_tree_model_iter_n_children( GTK_TREE_MODEL( img->thumbnail_model ), NULL );
		if( n > 0 )
			img_select_nth_slide( img, CLAMP( s->sel, 0, n - 1 ) );
	}
	g_free( txt );
	cur = idx;
	img->project_is_modified = ( cur != saved );
	img_refresh_window_title( img );
	busy = FALSE;
	update_items();
}

void
img_undo_do( img_window_struct *img )
{
	if( timer )
	{
		g_source_remove( timer );
		timer = 0;
		take( img );
	}
	if( ! states || cur <= 0 || img->preview_is_running )
		return;
	restore( img, cur - 1 );
}

void
img_redo_do( img_window_struct *img )
{
	if( ! states || cur < 0 || cur >= (gint)states->len - 1 || img->preview_is_running )
		return;
	restore( img, cur + 1 );
}

gboolean
img_undo_handle_key( img_window_struct *img, guint keyval, GdkModifierType state )
{
	GtkWidget *f;

	if( ! ( state & GDK_CONTROL_MASK ) )
		return( FALSE );
	if( keyval != GDK_KEY_z && keyval != GDK_KEY_Z && keyval != GDK_KEY_y && keyval != GDK_KEY_Y )
		return( FALSE );
	/* inside a text box the keys belong to the text */
	f = gtk_window_get_focus( GTK_WINDOW( img->photeko_window ) );
	if( f && GTK_IS_TEXT_VIEW( f ) )
		return( FALSE );
	if( keyval == GDK_KEY_y || keyval == GDK_KEY_Y || ( state & GDK_SHIFT_MASK ) )
		img_redo_do( img );
	else
		img_undo_do( img );
	return( TRUE );
}

static void undo_cb( GtkWidget *w, img_window_struct *img ) { (void)w; img_undo_do( img ); }
static void redo_cb( GtkWidget *w, img_window_struct *img ) { (void)w; img_redo_do( img ); }

GtkWidget *
img_undo_menu_new( img_window_struct *img )
{
	GtkWidget *top = gtk_menu_item_new_with_mnemonic( _("_Edit") ), *menu = gtk_menu_new();

	gtk_menu_item_set_submenu( GTK_MENU_ITEM( top ), menu );
	undo_item = gtk_menu_item_new_with_mnemonic( _("Undo   (Ctrl+Z)") );
	redo_item = gtk_menu_item_new_with_mnemonic( _("Redo   (Ctrl+Y)") );
	g_signal_connect( undo_item, "activate", G_CALLBACK( undo_cb ), img );
	g_signal_connect( redo_item, "activate", G_CALLBACK( redo_cb ), img );
	gtk_menu_shell_append( GTK_MENU_SHELL( menu ), undo_item );
	gtk_menu_shell_append( GTK_MENU_SHELL( menu ), redo_item );
	update_items();
	return( top );
}


/* ---- Automatic saving and recovery ------------------------------------------
 * Every minute, when the project has changes that were not saved, a copy is
 * written to ~/.local/share/photeko/recovery. The copy is removed when the
 * project is saved, closed or Photeko quits normally. If Photeko is closed
 * by a crash or a power cut, the next start offers to bring the work back. */

static guint    as_timer = 0;
static gboolean as_dirty = FALSE;
static gboolean as_owned = FALSE;   /* the copy on disk was written by this session */

static gchar *
as_dir( void )
{
	return( g_build_filename( g_get_user_data_dir(), "photeko", "recovery", NULL ) );
}

static gchar *
as_file( const gchar *name )
{
	gchar *d = as_dir(), *f = g_build_filename( d, name, NULL );
	g_free( d );
	return( f );
}

void
img_autosave_clear( void )
{
	/* a copy left by another session waits until the user is asked about it */
	if( as_owned )
		img_autosave_discard();
	as_dirty = FALSE;
}

void
img_autosave_discard( void )
{
	gchar *p = as_file( "autosave.photeko" ), *i = as_file( "autosave.info" );

	g_remove( p );
	g_remove( i );
	g_free( p );
	g_free( i );
	as_dirty = FALSE;
	as_owned = FALSE;
}

static void
as_write( img_window_struct *img )
{
	gchar     *d, *p, *i, *old_name, *info, *when;
	gboolean   old_mod;
	GDateTime *now;

	if( ! has_slides( img ) || img->preview_is_running || img->export_is_running )
		return;
	d = as_dir();
	g_mkdir_with_parents( d, 0700 );
	g_free( d );
	p = as_file( "autosave.photeko.tmp" );
	old_name = g_strdup( img->project_filename );
	old_mod = img->project_is_modified;
	img_save_slideshow( img, p, FALSE );
	/* saving the copy must not change the name or the state of the project */
	g_free( img->project_filename );
	img->project_filename = old_name;
	img->project_is_modified = old_mod;
	img_refresh_window_title( img );
	if( g_file_test( p, G_FILE_TEST_EXISTS ) )
	{
		gchar *fin = as_file( "autosave.photeko" );

		g_rename( p, fin );   /* the previous copy stays whole until the new one is written */
		g_free( fin );
		now = g_date_time_new_now_local();
		when = g_date_time_format( now, "%Y-%m-%d %H:%M" );
		g_date_time_unref( now );
		info = g_strdup_printf( "[recovery]\npid=%d\ntime=%s\nproject=%s\n", (int)getpid(), when,
								img->project_filename ? img->project_filename : "" );
		i = as_file( "autosave.info" );
		g_file_set_contents( i, info, -1, NULL );
		g_free( i );
		g_free( info );
		g_free( when );
		as_dirty = FALSE;
		as_owned = TRUE;
	}
	g_free( p );
}

static gboolean
as_tick( gpointer data )
{
	img_window_struct *img = data;

	if( as_dirty && img->project_is_modified )
		as_write( img );
	return( G_SOURCE_CONTINUE );
}

void
img_autosave_start( img_window_struct *img )
{
	const gchar *e = g_getenv( "PHOTEKO_AUTOSAVE_SECONDS" );   /* for testing */
	guint        secs = e ? CLAMP( atoi( e ), 2, 3600 ) : 60;

	if( ! as_timer )
		as_timer = g_timeout_add_seconds( secs, as_tick, img );
}

void
img_autosave_note_change( void )
{
	as_dirty = TRUE;
}

/* A copy left by a session that did not end normally: returns TRUE and the
 * time it was written. A copy of a Photeko that is still running is ignored. */
gboolean
img_autosave_available( gchar **when, gchar **project )
{
	gchar    *p = as_file( "autosave.photeko" ), *i = as_file( "autosave.info" );
	GKeyFile *kf = g_key_file_new();
	gboolean  ok = FALSE;

	if( g_file_test( p, G_FILE_TEST_EXISTS ) &&
		g_key_file_load_from_file( kf, i, G_KEY_FILE_NONE, NULL ) )
	{
		gint   pid = g_key_file_get_integer( kf, "recovery", "pid", NULL );
		gchar *comm = NULL, *cp = g_strdup_printf( "/proc/%d/comm", pid );
		gboolean alive = FALSE;

		if( pid > 0 && pid != (gint)getpid() && g_file_get_contents( cp, &comm, NULL, NULL ) )
			alive = strstr( comm, "photeko" ) != NULL;
		g_free( comm );
		g_free( cp );
		if( ! alive )
		{
			ok = TRUE;
			if( when )
				*when = g_key_file_get_string( kf, "recovery", "time", NULL );
			if( project )
				*project = g_key_file_get_string( kf, "recovery", "project", NULL );
		}
	}
	g_key_file_free( kf );
	g_free( p );
	g_free( i );
	return( ok );
}

/* Opens the copy; the project keeps its own name (or none) and stays marked
 * as not saved, so the user saves it where he wants */
void
img_autosave_recover( img_window_struct *img, const gchar *project )
{
	gchar *p = as_file( "autosave.photeko" ), *keep = as_file( "autosave.recovering.photeko" );

	/* loading resets the history, which removes the copy: load from another name */
	g_remove( keep );
	if( g_rename( p, keep ) == 0 )
	{
		img_load_slideshow( img, keep );
		g_remove( keep );
		g_free( img->project_filename );
		img->project_filename = ( project && *project ) ? g_strdup( project ) : NULL;
		if( img->project_filename )
		{
			g_free( img->project_current_dir );
			img->project_current_dir = g_path_get_dirname( img->project_filename );
		}
		img->project_is_modified = TRUE;
		img_refresh_window_title( img );
		as_write( img );   /* protected again right away */
	}
	g_free( p );
	g_free( keep );
}
