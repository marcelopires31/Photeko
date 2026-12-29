/*
 * Photeko - save slides as pictures.
 *
 * Every selected slide (all of them when none is selected) is drawn exactly
 * like a frame of the exported video: picture, template, text, clip lower third.
 */
#include <math.h>
#include <string.h>
#include <glib/gi18n.h>
#include <glib/gstdio.h>
#include "snapshot.h"
#include "logos.h"
#include "support.h"
#include "callbacks.h"
#include "template.h"
#include "festive.h"
#include "video.h"
#include "brand.h"
#include "subtitles.h"
#include "gtk4-compat.h"
#include "timeline.h"
#include "musicmix.h"

static void
img_snapshot_choose_folder( GtkButton *b, GtkWidget *parent )
{
	GtkWidget *fc = gtk_file_chooser_dialog_new( _("Choose the folder"), GTK_WINDOW( parent ),
												 GTK_FILE_CHOOSER_ACTION_SELECT_FOLDER,
												 _("_Cancel"), GTK_RESPONSE_CANCEL,
												 _("_Open"), GTK_RESPONSE_ACCEPT, NULL );
	const gchar *cur = g_object_get_data( G_OBJECT( b ), "folder" );

	if( cur )
		gtk_file_chooser_set_current_folder( GTK_FILE_CHOOSER( fc ), cur );
	if( gtk_dialog_run( GTK_DIALOG( fc ) ) == GTK_RESPONSE_ACCEPT )
	{
		gchar *f = gtk_file_chooser_get_filename( GTK_FILE_CHOOSER( fc ) );
		if( f )
		{
			g_object_set_data_full( G_OBJECT( b ), "folder", f, g_free );
			gtk_button_set_label( b, f );
		}
	}
	gtk_widget_destroy( fc );
}

static void
combo_add( GtkWidget *combo, const gchar *text )
{
	GtkTreeModel *m = gtk_combo_box_get_model( GTK_COMBO_BOX( combo ) );
	GtkTreeIter   it;
	gtk_list_store_append( GTK_LIST_STORE( m ), &it );
	gtk_list_store_set( GTK_LIST_STORE( m ), &it, 0, text, -1 );
}

static gboolean
render_slide( img_window_struct *img, slide_struct *s, gint k, const gchar *path, gboolean jpeg )
{
	gint             W = img->video_size[0] * k, H = img->video_size[1] * k;
	cairo_surface_t *out, *pic = NULL;
	cairo_t         *cr;
	ImgStopPoint     none = { 0, 0, 0, 1.0 }, *pt = &none;
	slide_struct    *save_cur = img->current_slide;
	gboolean         ok = FALSE;

	if( ! s->p_filename )
		return( FALSE );
	img_scale_image( s->p_filename, img->video_ratio, 0, H, img->distort_images,
					 img->background_color, NULL, &pic );
	if( ! pic )
		return( FALSE );
	if( s->no_points > 0 && s->points )
		pt = (ImgStopPoint *)s->points->data;

	out = cairo_image_surface_create( CAIRO_FORMAT_RGB24, W, H );
	cr = cairo_create( out );
	img->current_slide = s;
	img_draw_image_on_surface( cr, W, pic, pt, img );
	img_festive_render( cr, W, H, s, -1, 0 );
	img_layers_render_edit( img, cr, W, H );   /* titles over this slide, as in the editor */
	img_logos_draw( cr, W, H, -1 );
	if( s->subtitle )
		img_render_subtitle( img, cr, k, s->posX, s->posY, s->subtitle_angle, s->alignment,
							 pt->zoom, pt->offx, pt->offy, FALSE, FALSE, 1.0 );
	img->current_slide = save_cur;
	cairo_destroy( cr );

	if( jpeg )
	{
		GdkPixbuf *pb = gdk_pixbuf_get_from_surface( out, 0, 0, W, H );
		if( pb )
		{
			ok = gdk_pixbuf_save( pb, path, "jpeg", NULL, "quality", "95", NULL );
			g_object_unref( pb );
		}
	}
	else
		ok = cairo_surface_write_to_png( out, path ) == CAIRO_STATUS_SUCCESS;
	cairo_surface_destroy( out );
	cairo_surface_destroy( pic );
	return( ok );
}

void
img_save_images( GtkWidget *button, img_window_struct *img )
{
	GtkTreeModel *model = GTK_TREE_MODEL( img->thumbnail_model );
	GList        *sel, *l;
	GtkWidget    *dlg, *box, *fmt, *size, *row, *folder_btn;
	gchar        *folder = NULL, *base;
	gint          n = 0, done = 0, k, total;
	gboolean      jpeg;
	(void)button;

	if( img->preview_is_running || img->slides_nr == 0 )
		return;

	/* Selected slides, or all of them */
	sel = gtk_icon_view_get_selected_items( GTK_ICON_VIEW( img->active_icon ) );
	total = sel ? (gint)g_list_length( sel ) : img->slides_nr;

	dlg = gtk_dialog_new_with_buttons( _("Save as pictures"), GTK_WINDOW( img->photeko_window ),
									   GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
									   _("_Cancel"), GTK_RESPONSE_CANCEL,
									   _("_Save"), GTK_RESPONSE_ACCEPT, NULL );
	gtk_dialog_set_default_response( GTK_DIALOG( dlg ), GTK_RESPONSE_ACCEPT );
	gtk_widget_add_css_class( gtk_dialog_get_widget_for_response( GTK_DIALOG( dlg ), GTK_RESPONSE_ACCEPT ),
							  "suggested-action" );
	box = gtk_box_new( GTK_ORIENTATION_VERTICAL, 10 );
	gtk_widget_set_margin_top( box, 16 ); gtk_widget_set_margin_bottom( box, 8 );
	gtk_widget_set_margin_start( box, 20 ); gtk_widget_set_margin_end( box, 20 );
	gtk_box_pack_start( GTK_BOX( gtk_dialog_get_content_area( GTK_DIALOG( dlg ) ) ), box, TRUE, TRUE, 0 );

	{
		gchar *t = g_strdup_printf( ngettext( "%d picture, %d \xc3\x97 %d px at 1\xc3\x97",
											  "%d pictures, %d \xc3\x97 %d px at 1\xc3\x97", total ),
									total, img->video_size[0], img->video_size[1] );
		GtkWidget *lb = gtk_label_new( t );
		gtk_label_set_xalign( GTK_LABEL( lb ), 0 );
		gtk_box_pack_start( GTK_BOX( box ), lb, FALSE, FALSE, 0 );
		g_free( t );
	}
	{
		GtkWidget *lb = gtk_label_new( sel ? _("Only the selected slides are saved.") :
											 _("No slide is selected: all slides are saved.") );
		gtk_label_set_xalign( GTK_LABEL( lb ), 0 );
		gtk_widget_set_opacity( lb, 0.7 );
		gtk_box_pack_start( GTK_BOX( box ), lb, FALSE, FALSE, 0 );
	}

	fmt = _gtk_combo_box_new_text( FALSE );
	combo_add( fmt, _("PNG (no loss, best quality)") );
	combo_add( fmt, _("JPEG (smaller file, quality 95)") );
	gtk_combo_box_set_active( GTK_COMBO_BOX( fmt ), 0 );
	row = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 8 );
	gtk_box_pack_start( GTK_BOX( row ), gtk_label_new( _("Format:") ), FALSE, FALSE, 0 );
	gtk_box_pack_start( GTK_BOX( row ), fmt, TRUE, TRUE, 0 );
	gtk_box_pack_start( GTK_BOX( box ), row, FALSE, FALSE, 0 );

	size = _gtk_combo_box_new_text( FALSE );
	combo_add( size, _("Project size (1\xc3\x97)") );
	combo_add( size, _("Double size (2\xc3\x97, sharper)") );
	gtk_combo_box_set_active( GTK_COMBO_BOX( size ), 1 );
	row = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 8 );
	gtk_box_pack_start( GTK_BOX( row ), gtk_label_new( _("Size:") ), FALSE, FALSE, 0 );
	gtk_box_pack_start( GTK_BOX( row ), size, TRUE, TRUE, 0 );
	gtk_box_pack_start( GTK_BOX( box ), row, FALSE, FALSE, 0 );

	{
		const gchar *pics = g_get_user_special_dir( G_USER_DIRECTORY_PICTURES );
		folder = g_strdup( pics ? pics : g_get_home_dir() );
	}
	folder_btn = gtk_button_new_with_label( folder );
	gtk_widget_set_hexpand( folder_btn, TRUE );
	row = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 8 );
	gtk_box_pack_start( GTK_BOX( row ), gtk_label_new( _("Folder:") ), FALSE, FALSE, 0 );
	gtk_box_pack_start( GTK_BOX( row ), folder_btn, TRUE, TRUE, 0 );
	gtk_box_pack_start( GTK_BOX( box ), row, FALSE, FALSE, 0 );
	g_object_set_data_full( G_OBJECT( folder_btn ), "folder", folder, g_free );
	g_signal_connect( folder_btn, "clicked", G_CALLBACK( img_snapshot_choose_folder ), dlg );

	if( gtk_dialog_run( GTK_DIALOG( dlg ) ) != GTK_RESPONSE_ACCEPT )
	{
		gtk_widget_destroy( dlg );
		g_list_free_full( sel, (GDestroyNotify)gtk_tree_path_free );
		return;
	}
	folder = g_strdup( (const gchar *)g_object_get_data( G_OBJECT( folder_btn ), "folder" ) );
	g_mkdir_with_parents( folder, 0755 );
	jpeg = gtk_combo_box_get_active( GTK_COMBO_BOX( fmt ) ) == 1;
	k = gtk_combo_box_get_active( GTK_COMBO_BOX( size ) ) == 1 ? 2 : 1;
	gtk_widget_destroy( dlg );

	if( img->project_filename )
	{
		gchar *b = g_path_get_basename( img->project_filename );
		gchar *dot = strrchr( b, '.' );
		if( dot ) *dot = '\0';
		base = b;
	}
	else
		base = g_strdup( "photeko" );

	{
		GList *it = sel;
		GtkTreeIter iter;
		gboolean have = sel ? TRUE : gtk_tree_model_get_iter_first( model, &iter );

		while( have )
		{
			slide_struct *s;
			gchar        *file, *path;

			if( sel )
			{
				if( ! it ) break;
				gtk_tree_model_get_iter( model, &iter, it->data );
				it = it->next;
			}
			gtk_tree_model_get( model, &iter, 1, &s, -1 );
			n++;
			file = g_strdup_printf( "%s-%02d.%s", base, n, jpeg ? "jpg" : "png" );
			path = g_build_filename( folder, file, NULL );
			if( render_slide( img, s, k, path, jpeg ) )
				done++;
			g_free( file ); g_free( path );
			if( ! sel )
				have = gtk_tree_model_iter_next( model, &iter );
		}
	}
	g_list_free_full( sel, (GDestroyNotify)gtk_tree_path_free );
	img_message( img, done == n ? FALSE : TRUE, done == n ? _("%d pictures saved in %s") : _("Only %d pictures could be saved in %s"), done, folder );
	{
		GtkWidget *info = gtk_message_dialog_new( GTK_WINDOW( img->photeko_window ), GTK_DIALOG_MODAL,
			done == n ? GTK_MESSAGE_INFO : GTK_MESSAGE_WARNING, GTK_BUTTONS_OK,
			done == n ? _("%d pictures saved in %s") : _("Only %d pictures could be saved in %s"), done, folder );
		gtk_dialog_run( GTK_DIALOG( info ) );
		gtk_widget_destroy( info );
	}
	g_free( folder );
	g_free( base );
}

/* ---- the cover: the frame at the marked time ------------------------------ */

/* Draws the video at @t seconds: the slide on screen then (its still part),
 * the clip's frame at that moment, festive effect, titles, logos and text. */
static cairo_surface_t *
render_moment( img_window_struct *img, gdouble t, gint W, gint H )
{
	GtkTreeModel    *model = GTK_TREE_MODEL( img->thumbnail_model );
	GtkTreeIter      it;
	slide_struct    *s = NULL, *save_cur = img->current_slide;
	gdouble          a = 0, local = 0;
	cairo_surface_t *out, *pic = NULL;
	cairo_t         *cr;
	ImgStopPoint     none = { 0, 0, 0, 1.0 }, *pt = &none;
	gchar           *file = NULL;

	if( gtk_tree_model_get_iter_first( model, &it ) )
		do
		{
			slide_struct *c;
			gdouble       st, end;

			gtk_tree_model_get( model, &it, 1, &c, -1 );
			st = a + ( c->render ? c->speed : 0 );
			end = st + c->duration;
			s = c;
			local = MAX( 0, t - st );
			if( t < end )
				break;
			a = end;
		}
		while( gtk_tree_model_iter_next( model, &it ) );
	if( ! s )
		return( NULL );
	local = MIN( local, s->duration );

	if( s->video_path )
		file = img_video_frame_file( s, local );
	else if( s->p_filename )
		file = g_strdup( s->p_filename );
	if( ! file )
		return( NULL );
	img_scale_image( file, img->video_ratio, 0, H, img->distort_images,
					 img->background_color, NULL, &pic );
	g_free( file );
	if( ! pic )
		return( NULL );
	if( s->no_points > 0 && s->points )
		pt = (ImgStopPoint *)s->points->data;

	out = cairo_image_surface_create( CAIRO_FORMAT_RGB24, W, H );
	cr = cairo_create( out );
	img->current_slide = s;
	img_draw_image_on_surface( cr, W, pic, pt, img );
	img_festive_render( cr, W, H, s, local, s->duration );
	img_layers_render( cr, W, H, t );          /* titles on screen at that moment */
	img_logos_draw( cr, W, H, t );
	if( s->subtitle )
		img_render_subtitle( img, cr, (gdouble)W / img->video_size[0], s->posX, s->posY, s->subtitle_angle,
							 s->alignment, pt->zoom, pt->offx, pt->offy, FALSE, FALSE, 1.0 );
	img->current_slide = save_cur;
	cairo_destroy( cr );
	cairo_surface_destroy( pic );
	return( out );
}

void
img_save_cover( GtkWidget *button, img_window_struct *img )
{
	GtkWidget       *dlg, *box, *fmt, *size, *row, *entry, *lb;
	gdouble          t = img_timeline_cursor();
	gchar           *base, *dir, *path, *when;
	gint             W, H, OW, OH, k;
	gboolean         jpeg, ok = FALSE;
	cairo_surface_t *frame;
	(void)button;

	if( img->preview_is_running || img->slides_nr == 0 )
		return;
	if( t < 0 )
		t = img->current_slide ? img_slide_start_time( img, img->current_slide ) +
								 ( img->current_slide->render ? img->current_slide->speed : 0 ) : 0;
	t = CLAMP( t, 0, MAX( 0, img->total_secs - 0.04 ) );

	dlg = gtk_dialog_new_with_buttons( _("Save the cover"), GTK_WINDOW( img->photeko_window ),
									   GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
									   _("_Cancel"), GTK_RESPONSE_CANCEL,
									   _("_Save"), GTK_RESPONSE_ACCEPT, NULL );
	gtk_dialog_set_default_response( GTK_DIALOG( dlg ), GTK_RESPONSE_ACCEPT );
	gtk_widget_add_css_class( gtk_dialog_get_widget_for_response( GTK_DIALOG( dlg ), GTK_RESPONSE_ACCEPT ),
							  "suggested-action" );
	box = gtk_box_new( GTK_ORIENTATION_VERTICAL, 10 );
	gtk_widget_set_margin_top( box, 16 ); gtk_widget_set_margin_bottom( box, 8 );
	gtk_widget_set_margin_start( box, 20 ); gtk_widget_set_margin_end( box, 20 );
	gtk_box_pack_start( GTK_BOX( gtk_dialog_get_content_area( GTK_DIALOG( dlg ) ) ), box, TRUE, TRUE, 0 );

	when = g_strdup_printf( "%d:%04.1f", (gint)( t / 60 ), fmod( t, 60 ) );
	{
		gchar *txt = g_strdup_printf( _("The frame at %s, with its titles and logos, for the cover or thumbnail of the video."), when );
		lb = gtk_label_new( txt );
		gtk_label_set_wrap( GTK_LABEL( lb ), TRUE );
		gtk_label_set_xalign( GTK_LABEL( lb ), 0 );
		gtk_box_pack_start( GTK_BOX( box ), lb, FALSE, FALSE, 0 );
		g_free( txt );
	}
	lb = gtk_label_new( _("To pick another moment, click the timeline ruler there first.") );
	gtk_label_set_xalign( GTK_LABEL( lb ), 0 );
	gtk_widget_set_opacity( lb, 0.7 );
	gtk_box_pack_start( GTK_BOX( box ), lb, FALSE, FALSE, 0 );

	fmt = _gtk_combo_box_new_text( FALSE );
	combo_add( fmt, _("JPEG (smaller file, quality 92)") );
	combo_add( fmt, _("PNG (no loss, best quality)") );
	gtk_combo_box_set_active( GTK_COMBO_BOX( fmt ), 0 );
	row = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 8 );
	gtk_box_pack_start( GTK_BOX( row ), gtk_label_new( _("Format:") ), FALSE, FALSE, 0 );
	gtk_box_pack_start( GTK_BOX( row ), fmt, TRUE, TRUE, 0 );
	gtk_box_pack_start( GTK_BOX( box ), row, FALSE, FALSE, 0 );

	size = _gtk_combo_box_new_text( FALSE );
	{
		gchar *t1 = g_strdup_printf( _("Project size (%d × %d)"), img->video_size[0], img->video_size[1] );
		combo_add( size, t1 );
		g_free( t1 );
	}
	combo_add( size, _("1280 wide (YouTube thumbnail)") );
	combo_add( size, _("Double size (2×, sharper)") );
	gtk_combo_box_set_active( GTK_COMBO_BOX( size ), 0 );
	row = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 8 );
	gtk_box_pack_start( GTK_BOX( row ), gtk_label_new( _("Size:") ), FALSE, FALSE, 0 );
	gtk_box_pack_start( GTK_BOX( row ), size, TRUE, TRUE, 0 );
	gtk_box_pack_start( GTK_BOX( box ), row, FALSE, FALSE, 0 );

	if( img->project_filename )
	{
		gchar *b = g_path_get_basename( img->project_filename );
		gchar *dot = strrchr( b, '.' );
		if( dot ) *dot = '\0';
		base = b;
		dir = g_path_get_dirname( img->project_filename );
	}
	else
	{
		const gchar *pics = g_get_user_special_dir( G_USER_DIRECTORY_PICTURES );
		base = g_strdup( "photeko" );
		dir = g_strdup( pics ? pics : g_get_home_dir() );
	}
	{
		gchar *name = g_strdup_printf( "%s-%s.jpg", base, _("cover") );
		path = g_build_filename( dir, name, NULL );
		g_free( name );
	}
	entry = gtk_entry_new();
	gtk_editable_set_text( GTK_EDITABLE( entry ), path );
	gtk_widget_set_hexpand( entry, TRUE );
	row = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 8 );
	gtk_box_pack_start( GTK_BOX( row ), gtk_label_new( _("File:") ), FALSE, FALSE, 0 );
	gtk_box_pack_start( GTK_BOX( row ), entry, TRUE, TRUE, 0 );
	gtk_box_pack_start( GTK_BOX( box ), row, FALSE, FALSE, 0 );
	g_free( path );

	if( gtk_dialog_run( GTK_DIALOG( dlg ) ) != GTK_RESPONSE_ACCEPT )
	{
		gtk_widget_destroy( dlg );
		g_free( base ); g_free( dir ); g_free( when );
		return;
	}
	jpeg = gtk_combo_box_get_active( GTK_COMBO_BOX( fmt ) ) == 0;
	k = gtk_combo_box_get_active( GTK_COMBO_BOX( size ) );
	path = g_strdup( gtk_editable_get_text( GTK_EDITABLE( entry ) ) );
	gtk_widget_destroy( dlg );

	/* the extension follows the format */
	{
		gchar *dot = strrchr( path, '.' ), *slash = strrchr( path, G_DIR_SEPARATOR );
		gchar *p2;

		if( dot && ( ! slash || dot > slash ) )
			*dot = '\0';
		p2 = g_strconcat( path, jpeg ? ".jpg" : ".png", NULL );
		g_free( path );
		path = p2;
	}

	W = img->video_size[0] * ( k == 2 ? 2 : 1 );
	H = img->video_size[1] * ( k == 2 ? 2 : 1 );
	frame = render_moment( img, t, W, H );
	if( frame )
	{
		cairo_surface_t *out = frame;

		OW = W; OH = H;
		if( k == 1 && W != 1280 )
		{
			cairo_t *cr;

			OW = 1280;
			OH = (gint)floor( 1280.0 * H / W + 0.5 );
			out = cairo_image_surface_create( CAIRO_FORMAT_RGB24, OW, OH );
			cr = cairo_create( out );
			cairo_scale( cr, (gdouble)OW / W, (gdouble)OH / H );
			cairo_set_source_surface( cr, frame, 0, 0 );
			cairo_pattern_set_filter( cairo_get_source( cr ), CAIRO_FILTER_BEST );
			cairo_paint( cr );
			cairo_destroy( cr );
		}
		if( jpeg )
		{
			GdkPixbuf *pb = gdk_pixbuf_get_from_surface( out, 0, 0, OW, OH );
			if( pb )
			{
				ok = gdk_pixbuf_save( pb, path, "jpeg", NULL, "quality", "92", NULL );
				g_object_unref( pb );
			}
		}
		else
			ok = cairo_surface_write_to_png( out, path ) == CAIRO_STATUS_SUCCESS;
		if( out != frame )
			cairo_surface_destroy( out );
		cairo_surface_destroy( frame );
	}
	img_message( img, ! ok, ok ? _("Cover saved: %s\n") : _("Could not save the cover %s\n"), path );
	{
		GtkWidget *info = gtk_message_dialog_new( GTK_WINDOW( img->photeko_window ), GTK_DIALOG_MODAL,
			ok ? GTK_MESSAGE_INFO : GTK_MESSAGE_WARNING, GTK_BUTTONS_OK,
			ok ? _("Cover saved: %s\n") : _("Could not save the cover %s\n"), path );
		gtk_dialog_run( GTK_DIALOG( info ) );
		gtk_widget_destroy( info );
	}
	g_free( path ); g_free( base ); g_free( dir ); g_free( when );
}
