/*
 *  Copyright (c) 2026 Photeko contributors
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 */

/* Media panel (project bin): every photo, video and music of the project,
 * with a small picture, kept apart from the timeline. Import fills it without
 * touching the timeline; items are dragged to the timeline (or double-clicked
 * to go to the end). The list is saved in the project ("[media]"). */

#include <string.h>
#include <math.h>
#include "media.h"
#include "support.h"
#include "callbacks.h"
#include "audio.h"
#include "video.h"
#include "musicmix.h"
#include "timeline.h"

static GPtrArray *items = NULL;          /* paths, in the order they came in */
static GtkWidget *list = NULL;           /* GtkListBox */
static GtkWidget *filter_dd = NULL;
static GtkWidget *empty_lbl = NULL;
static img_window_struct *G = NULL;

static void rebuild( void );

gint
img_media_kind( const gchar *path )
{
	gchar *ct, *mime;
	gint   k = MEDIA_NONE;
	const gchar *dot;

	if( ! path )
		return( MEDIA_NONE );
	ct = g_content_type_guess( path, NULL, 0, NULL );
	mime = ct ? g_content_type_get_mime_type( ct ) : NULL;
	if( mime )
	{
		if( g_str_has_prefix( mime, "image/" ) )
			k = MEDIA_IMAGE;
		else if( g_str_has_prefix( mime, "video/" ) )
			k = MEDIA_VIDEO;
		else if( g_str_has_prefix( mime, "audio/" ) )
			k = MEDIA_AUDIO;
	}
	g_free( mime );
	g_free( ct );
	if( k != MEDIA_NONE )
		return( k );

	/* no MIME database: go by the name */
	dot = strrchr( path, '.' );
	if( dot )
	{
		gchar *e = g_ascii_strdown( dot + 1, -1 );
		const gchar *img_e[] = { "jpg", "jpeg", "png", "gif", "bmp", "tif", "tiff", "webp", "heic", "svg", NULL };
		const gchar *vid_e[] = { "mp4", "mkv", "mov", "avi", "webm", "m4v", "mpg", "mpeg", "3gp", "wmv", NULL };
		const gchar *aud_e[] = { "mp3", "ogg", "flac", "wav", "m4a", "aac", "opus", "oga", NULL };

		if( g_strv_contains( img_e, e ) )
			k = MEDIA_IMAGE;
		else if( g_strv_contains( vid_e, e ) )
			k = MEDIA_VIDEO;
		else if( g_strv_contains( aud_e, e ) )
			k = MEDIA_AUDIO;
		g_free( e );
	}
	return( k );
}

static gboolean
has_item( const gchar *path )
{
	guint i;

	for( i = 0; items && i < items->len; i++ )
		if( ! g_strcmp0( g_ptr_array_index( items, i ), path ) )
			return( TRUE );
	return( FALSE );
}

void
img_media_add( img_window_struct *img, const gchar *path )
{
	(void)img;
	if( ! path || ! *path || img_media_kind( path ) == MEDIA_NONE || has_item( path ) )
		return;
	if( ! items )
		items = g_ptr_array_new_with_free_func( g_free );
	g_ptr_array_add( items, g_strdup( path ) );
	rebuild();
}

void
img_media_clear( void )
{
	if( items )
		g_ptr_array_set_size( items, 0 );
	rebuild();
}

void
img_media_save( GKeyFile *kf )
{
	if( ! items || items->len == 0 )
		return;
	g_key_file_set_string_list( kf, "media", "files",
								(const gchar * const *)items->pdata, items->len );
}

void
img_media_load( img_window_struct *img, GKeyFile *kf )
{
	gchar **v = g_key_file_get_string_list( kf, "media", "files", NULL, NULL );
	gint    i;

	for( i = 0; v && v[i]; i++ )
		if( g_file_test( v[i], G_FILE_TEST_EXISTS ) )
			img_media_add( img, v[i] );
	g_strfreev( v );
}

void
img_media_sync( img_window_struct *img )
{
	GtkTreeIter it;
	GtkTreeModel *m = GTK_TREE_MODEL( img->thumbnail_model );

	if( gtk_tree_model_get_iter_first( m, &it ) )
		do
		{
			slide_struct *s = NULL;
			gtk_tree_model_get( m, &it, 1, &s, -1 );
			if( s && s->video_path )
				img_media_add( img, s->video_path );
			else if( s && s->o_filename )
				img_media_add( img, s->o_filename );
		}
		while( gtk_tree_model_iter_next( m, &it ) );

	m = GTK_TREE_MODEL( img->music_file_liststore );
	if( gtk_tree_model_get_iter_first( m, &it ) )
		do
		{
			gchar *dir = NULL, *file = NULL, *p;
			gtk_tree_model_get( m, &it, 0, &dir, 1, &file, -1 );
			p = g_build_filename( dir ? dir : "", file ? file : "", NULL );
			img_media_add( img, p );
			g_free( p );
			g_free( dir );
			g_free( file );
		}
		while( gtk_tree_model_iter_next( m, &it ) );
}

/* ---- putting media on the timeline -------------------------------------- */

static gint
music_rows( img_window_struct *img )
{
	return( gtk_tree_model_iter_n_children( GTK_TREE_MODEL( img->music_file_liststore ), NULL ) );
}

void
img_media_place( img_window_struct *img, GSList *files, gint slide_index, gint lane, gdouble t )
{
	GSList  *l;
	gint     n0 = img->slides_nr, added, music_added = 0, first_music = -1;
	gdouble  at = t;

	if( img->preview_is_running || img->export_is_running )
	{
		g_slist_free_full( files, g_free );
		return;
	}
	for( l = files; l; l = l->next )
	{
		const gchar *f = l->data;

		switch( img_media_kind( f ) )
		{
			case MEDIA_IMAGE:
				img_add_slides( g_slist_prepend( NULL, g_strdup( f ) ), img );
				break;
			case MEDIA_VIDEO:
				img_video_add_files( img, g_slist_prepend( NULL, g_strdup( f ) ) );
				break;
			case MEDIA_AUDIO:
			{
				gint before = music_rows( img );

				img_add_audio_files( (gchar *)f, img );
				if( music_rows( img ) > before )
				{
					GtkTreeIter it;
					gint idx = before, secs = 0;

					if( first_music < 0 )
						first_music = idx;
					music_added++;
					img_media_add( img, f );
					if( lane >= 0 )
						img_music_set_lane( img, idx, lane );
					if( at >= 0 &&
						gtk_tree_model_iter_nth_child( GTK_TREE_MODEL( img->music_file_liststore ), &it, NULL, idx ) )
					{
						gdouble fin = 0, fout = 0;

						gtk_tree_model_get( GTK_TREE_MODEL( img->music_file_liststore ), &it,
											3, &secs, MUS_COL_FIN, &fin, MUS_COL_FOUT, &fout, -1 );
						img_music_set_track( img, idx, TRUE, at, fin, fout );
						at += MAX( 1, secs );   /* several files dropped together: one after the other */
					}
				}
				break;
			}
			default:
				img_message( img, TRUE, _("%s is not a picture, a video or a music file.\n"), f );
				break;
		}
	}
	g_slist_free_full( files, g_free );

	added = img->slides_nr - n0;
	if( added > 0 && slide_index >= 0 && slide_index < n0 )
	{
		/* the new slides came in at the end: move them to where they were dropped */
		gint *order = g_new( gint, img->slides_nr ), i, k = 0;
		GtkTreeIter it;

		for( i = 0; i < slide_index; i++ )
			order[k++] = i;
		for( i = 0; i < added; i++ )
			order[k++] = n0 + i;
		for( i = slide_index; i < n0; i++ )
			order[k++] = i;
		gtk_list_store_reorder( img->thumbnail_model, order );
		g_free( order );
		if( slide_index == 0 && img->bye_bye_transition &&
			gtk_tree_model_get_iter_first( GTK_TREE_MODEL( img->thumbnail_model ), &it ) )
		{
			slide_struct *first = NULL;
			gtk_tree_model_get( GTK_TREE_MODEL( img->thumbnail_model ), &it, 1, &first, -1 );
			if( first )
			{
				img->final_transition.render = first->render;
				img->final_transition.speed = first->speed;
			}
		}
		img_set_total_slideshow_duration( img );
		img_taint_project( img );
		img_select_nth_slide( img, slide_index );
	}
	if( music_added )
	{
		gchar *time;

		img_update_inc_audio_display( img );
		time = img_convert_seconds_to_time( img->total_music_secs );
		gtk_label_set_text( GTK_LABEL( img->music_time_data ), time );
		g_free( time );
	}
	img_timeline_refresh();
}

/* ---- the panel ------------------------------------------------------------ */

static GSList *
selected_paths( GtkListBoxRow *also )
{
	GList  *rows = gtk_list_box_get_selected_rows( GTK_LIST_BOX( list ) ), *r;
	GSList *out = NULL;
	gboolean in = FALSE;

	for( r = rows; r; r = r->next )
		if( r->data == also )
			in = TRUE;
	if( also && ! in )
		out = g_slist_prepend( NULL, g_strdup( g_object_get_data( G_OBJECT( also ), "path" ) ) );
	else
	{
		/* in the order of the list */
		GtkListBoxRow *row;
		gint i;

		for( i = 0; ( row = gtk_list_box_get_row_at_index( GTK_LIST_BOX( list ), i ) ); i++ )
			if( gtk_list_box_row_is_selected( row ) )
				out = g_slist_append( out, g_strdup( g_object_get_data( G_OBJECT( row ), "path" ) ) );
	}
	g_list_free( rows );
	return( out );
}

static GdkContentProvider *
drag_prepare( GtkDragSource *src, gdouble x, gdouble y, gpointer data )
{
	GtkListBoxRow *row = data;
	GSList *paths = selected_paths( row ), *l, *gfiles = NULL;
	GdkFileList *fl;
	GdkContentProvider *cp;
	GdkPaintable *icon = g_object_get_data( G_OBJECT( row ), "thumb" );
	(void)x; (void)y;

	for( l = paths; l; l = l->next )
		gfiles = g_slist_append( gfiles, g_file_new_for_path( l->data ) );
	g_slist_free_full( paths, g_free );
	if( ! gfiles )
		return( NULL );
	fl = gdk_file_list_new_from_list( gfiles );
	g_slist_free_full( gfiles, g_object_unref );
	cp = gdk_content_provider_new_typed( GDK_TYPE_FILE_LIST, fl );
	g_boxed_free( GDK_TYPE_FILE_LIST, fl );
	if( icon )
		gtk_drag_source_set_icon( src, icon, 0, 0 );
	return( cp );
}

static GtkWidget *
make_row( const gchar *path )
{
	GtkWidget *row = gtk_list_box_row_new();
	GtkWidget *box = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 8 );
	GtkWidget *txt = gtk_box_new( GTK_ORIENTATION_VERTICAL, 0 );
	GtkWidget *pic, *name, *info;
	gchar     *base = g_path_get_basename( path ), *detail = NULL;
	gint       kind = img_media_kind( path );
	GdkTexture *tex = NULL;

	if( kind == MEDIA_IMAGE )
	{
		GdkPixbuf *pb = gdk_pixbuf_new_from_file_at_scale( path, 160, 160, TRUE, NULL );
		if( pb )
		{
			/* upright, then cropped to fill 64 x 40 */
			GdkPixbuf *o = gdk_pixbuf_apply_embedded_orientation( pb );
			gint    w = gdk_pixbuf_get_width( o ), h = gdk_pixbuf_get_height( o );
			gdouble k = MAX( 64.0 / w, 40.0 / h );
			gint    sw = MAX( 64, (gint)ceil( w * k ) ), sh = MAX( 40, (gint)ceil( h * k ) );
			GdkPixbuf *sc = gdk_pixbuf_scale_simple( o, sw, sh, GDK_INTERP_BILINEAR );
			GdkPixbuf *cut = gdk_pixbuf_new_subpixbuf( sc, ( sw - 64 ) / 2, ( sh - 40 ) / 2, 64, 40 );

			tex = gdk_texture_new_for_pixbuf( cut );
			g_object_unref( cut );
			g_object_unref( sc );
			g_object_unref( o );
			g_object_unref( pb );
		}
		detail = g_strdup( _("Picture") );
	}
	else if( kind == MEDIA_VIDEO )
		detail = g_strdup( _("Video") );
	else
	{
		gint   secs = 0;
		gchar *len = G ? img_get_audio_length( G, (gchar *)path, &secs ) : NULL;
		detail = len ? g_strdup_printf( _("Music · %s"), len ) : g_strdup( _("Music") );
		g_free( len );
	}

	if( tex )
	{
		pic = gtk_picture_new_for_paintable( GDK_PAINTABLE( tex ) );
		gtk_picture_set_can_shrink( GTK_PICTURE( pic ), FALSE );
		g_object_set_data_full( G_OBJECT( row ), "thumb", tex, g_object_unref );
	}
	else
	{
		pic = gtk_image_new_from_icon_name( kind == MEDIA_VIDEO ? "video-x-generic" : "audio-x-generic" );
		gtk_image_set_pixel_size( GTK_IMAGE( pic ), 32 );
	}
	gtk_widget_set_size_request( pic, 64, 40 );
	gtk_widget_add_css_class( pic, kind == MEDIA_AUDIO ? "media-audio" : ( kind == MEDIA_VIDEO ? "media-video" : "media-image" ) );

	name = gtk_label_new( base );
	gtk_label_set_xalign( GTK_LABEL( name ), 0 );
	gtk_label_set_ellipsize( GTK_LABEL( name ), PANGO_ELLIPSIZE_MIDDLE );
	info = gtk_label_new( detail );
	gtk_label_set_xalign( GTK_LABEL( info ), 0 );
	gtk_widget_add_css_class( info, "dim-label" );
	gtk_box_append( GTK_BOX( txt ), name );
	gtk_box_append( GTK_BOX( txt ), info );
	gtk_widget_set_valign( txt, GTK_ALIGN_CENTER );
	gtk_widget_set_hexpand( txt, TRUE );
	gtk_box_append( GTK_BOX( box ), pic );
	gtk_box_append( GTK_BOX( box ), txt );
	gtk_widget_set_margin_top( box, 3 );
	gtk_widget_set_margin_bottom( box, 3 );
	gtk_widget_set_margin_start( box, 4 );
	gtk_list_box_row_set_child( GTK_LIST_BOX_ROW( row ), box );
	gtk_widget_set_tooltip_text( row, path );
	g_object_set_data_full( G_OBJECT( row ), "path", g_strdup( path ), g_free );
	g_object_set_data( G_OBJECT( row ), "kind", GINT_TO_POINTER( kind ) );

	{
		GtkDragSource *ds = gtk_drag_source_new();
		gtk_drag_source_set_actions( ds, GDK_ACTION_COPY );
		g_signal_connect( ds, "prepare", G_CALLBACK( drag_prepare ), row );
		gtk_widget_add_controller( row, GTK_EVENT_CONTROLLER( ds ) );
	}
	g_free( base );
	g_free( detail );
	return( row );
}

static void
rebuild( void )
{
	GtkWidget *c;
	guint i;

	if( ! list )
		return;
	while( ( c = gtk_widget_get_first_child( list ) ) )
		gtk_list_box_remove( GTK_LIST_BOX( list ), c );
	for( i = 0; items && i < items->len; i++ )
		gtk_list_box_append( GTK_LIST_BOX( list ), make_row( g_ptr_array_index( items, i ) ) );
}

static gboolean
filter_func( GtkListBoxRow *row, gpointer data )
{
	guint f = filter_dd ? gtk_drop_down_get_selected( GTK_DROP_DOWN( filter_dd ) ) : 0;
	gint  k = GPOINTER_TO_INT( g_object_get_data( G_OBJECT( row ), "kind" ) );
	(void)data;
	return( f == 0 || (gint)f == k );
}

static void
filter_changed( GObject *o, GParamSpec *p, gpointer d )
{
	(void)o; (void)p; (void)d;
	gtk_list_box_invalidate_filter( GTK_LIST_BOX( list ) );
}

static void
row_activated( GtkListBox *box, GtkListBoxRow *row, img_window_struct *img )
{
	(void)box;
	img_media_place( img, selected_paths( row ), -1, -1, -1 );
}

static void
put_on_timeline( GtkButton *b, img_window_struct *img )
{
	GSList *p = selected_paths( NULL );
	(void)b;
	if( p )
		img_media_place( img, p, -1, -1, -1 );
}

static void
remove_from_list( GtkButton *b, img_window_struct *img )
{
	GSList *p = selected_paths( NULL ), *l;
	(void)b; (void)img;

	for( l = p; l; l = l->next )
	{
		guint i;
		for( i = 0; items && i < items->len; i++ )
			if( ! g_strcmp0( g_ptr_array_index( items, i ), l->data ) )
			{
				g_ptr_array_remove_index( items, i );
				break;
			}
	}
	g_slist_free_full( p, g_free );
	rebuild();
}

static void
import_files( GtkButton *b, img_window_struct *img )
{
	GtkWidget     *dlg;
	GtkFileFilter *all_media, *f;
	GSList        *files = NULL, *l;
	(void)b;

	dlg = gtk_file_chooser_dialog_new( _("Import pictures, videos and music"),
									   GTK_WINDOW( img->photeko_window ),
									   GTK_FILE_CHOOSER_ACTION_OPEN,
									   "_Cancel", GTK_RESPONSE_CANCEL,
									   "_Open", GTK_RESPONSE_ACCEPT, NULL );
	all_media = gtk_file_filter_new();
	gtk_file_filter_set_name( all_media, _("Pictures, videos and music") );
	gtk_file_filter_add_pixbuf_formats( all_media );
	gtk_file_filter_add_mime_type( all_media, "video/*" );
	gtk_file_filter_add_mime_type( all_media, "audio/*" );
	gtk_file_filter_add_pattern( all_media, "*.mp3" );
	gtk_file_filter_add_pattern( all_media, "*.ogg" );
	gtk_file_filter_add_pattern( all_media, "*.flac" );
	gtk_file_filter_add_pattern( all_media, "*.wav" );
	gtk_file_chooser_add_filter( GTK_FILE_CHOOSER( dlg ), all_media );
	f = gtk_file_filter_new();
	gtk_file_filter_set_name( f, _("All files") );
	gtk_file_filter_add_pattern( f, "*" );
	gtk_file_chooser_add_filter( GTK_FILE_CHOOSER( dlg ), f );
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
	for( l = files; l; l = l->next )
	{
		if( img_media_kind( l->data ) == MEDIA_NONE )
			img_message( img, TRUE, _("%s is not a picture, a video or a music file.\n"), (gchar *)l->data );
		img_media_add( img, l->data );
	}
	if( files )
		img_taint_project( img );
	g_slist_free_full( files, g_free );
}

/* Files dropped from the file manager on the panel: into the list only */
static gboolean
panel_drop( GtkDropTarget *t, const GValue *v, gdouble x, gdouble y, img_window_struct *img )
{
	GSList *l;
	(void)t; (void)x; (void)y;

	if( ! G_VALUE_HOLDS( v, GDK_TYPE_FILE_LIST ) )
		return( FALSE );
	for( l = gdk_file_list_get_files( g_value_get_boxed( v ) ); l; l = l->next )
	{
		gchar *p = g_file_get_path( l->data );
		img_media_add( img, p );
		g_free( p );
	}
	img_taint_project( img );
	return( TRUE );
}

GtkWidget *
img_media_panel( img_window_struct *img )
{
	GtkWidget *vbox = gtk_box_new( GTK_ORIENTATION_VERTICAL, 6 );
	GtkWidget *bar = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 6 );
	GtkWidget *imp = gtk_button_new_with_label( _("Import…") );
	GtkWidget *put = gtk_button_new_with_label( _("Put on the timeline") );
	GtkWidget *rem = gtk_button_new_with_label( _("Remove from the list") );
	GtkWidget *hint = gtk_label_new( _("Drag to the timeline: pictures and videos to the V1 track (between the slides), music to A2, A3 or A4 (at the time where you drop it). Double-click puts it at the end. Import only adds to this list."));
	GtkWidget *sw = gtk_scrolled_window_new();
	const gchar *kinds[] = { N_("Everything"), N_("Pictures"), N_("Videos"), N_("Music"), NULL };
	const gchar *tk[5];
	gint i;

	G = img;
	for( i = 0; kinds[i]; i++ )
		tk[i] = gettext( kinds[i] );
	tk[i] = NULL;
	filter_dd = gtk_drop_down_new_from_strings( tk );
	gtk_widget_set_tooltip_text( filter_dd, _("Show only one kind of file") );
	g_signal_connect( filter_dd, "notify::selected", G_CALLBACK( filter_changed ), NULL );

	gtk_widget_add_css_class( imp, "suggested-action" );
	gtk_widget_set_tooltip_text( imp, _("Adds pictures, videos and music to this list, without putting them on the timeline") );
	gtk_widget_set_tooltip_text( put, _("Puts the selected items at the end of the timeline (pictures and videos as slides, music on the music tracks)") );
	gtk_widget_set_tooltip_text( rem, _("Takes the selected items out of this list. What is already on the timeline stays there.") );
	g_signal_connect( imp, "clicked", G_CALLBACK( import_files ), img );
	g_signal_connect( put, "clicked", G_CALLBACK( put_on_timeline ), img );
	g_signal_connect( rem, "clicked", G_CALLBACK( remove_from_list ), img );
	gtk_box_append( GTK_BOX( bar ), imp );
	gtk_box_append( GTK_BOX( bar ), put );
	gtk_box_append( GTK_BOX( bar ), rem );
	gtk_widget_set_hexpand( filter_dd, TRUE );
	gtk_widget_set_halign( filter_dd, GTK_ALIGN_END );
	gtk_box_append( GTK_BOX( bar ), filter_dd );

	gtk_label_set_wrap( GTK_LABEL( hint ), TRUE );
	gtk_label_set_xalign( GTK_LABEL( hint ), 0 );
	gtk_widget_add_css_class( hint, "dim-label" );

	list = gtk_list_box_new();
	gtk_list_box_set_selection_mode( GTK_LIST_BOX( list ), GTK_SELECTION_MULTIPLE );
	gtk_list_box_set_activate_on_single_click( GTK_LIST_BOX( list ), FALSE );
	gtk_list_box_set_filter_func( GTK_LIST_BOX( list ), filter_func, NULL, NULL );
	g_signal_connect( list, "row-activated", G_CALLBACK( row_activated ), img );
	empty_lbl = gtk_label_new( _("No media yet. Use Import…, the Add buttons at the top, or drag files here from the file manager.") );
	gtk_label_set_wrap( GTK_LABEL( empty_lbl ), TRUE );
	gtk_widget_add_css_class( empty_lbl, "dim-label" );
	gtk_widget_set_margin_top( empty_lbl, 12 );
	gtk_list_box_set_placeholder( GTK_LIST_BOX( list ), empty_lbl );

	gtk_scrolled_window_set_child( GTK_SCROLLED_WINDOW( sw ), list );
	gtk_scrolled_window_set_policy( GTK_SCROLLED_WINDOW( sw ), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC );
	gtk_widget_set_vexpand( sw, TRUE );
	{
		GtkDropTarget *drop = gtk_drop_target_new( GDK_TYPE_FILE_LIST, GDK_ACTION_COPY );
		g_signal_connect( drop, "drop", G_CALLBACK( panel_drop ), img );
		gtk_widget_add_controller( sw, GTK_EVENT_CONTROLLER( drop ) );
	}

	gtk_box_append( GTK_BOX( vbox ), bar );
	gtk_box_append( GTK_BOX( vbox ), hint );
	gtk_box_append( GTK_BOX( vbox ), sw );
	gtk_widget_set_margin_start( vbox, 8 );
	gtk_widget_set_margin_end( vbox, 8 );
	gtk_widget_set_margin_top( vbox, 8 );
	gtk_widget_set_margin_bottom( vbox, 8 );
	rebuild();
	return( vbox );
}
