/*
 *  Copyright (c) 2026 Photeko contributors
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 */

/* Logos of the project: images placed anywhere on the frame. */

#include <math.h>
#include <string.h>
#include "logos.h"
#include "brand.h"
#include "canvas.h"
#include "callbacks.h"
#include "support.h"
#include "gtk4-compat.h"

typedef struct
{
	gchar           *path;
	gdouble          x, y, w;      /* top-left corner and width, fractions of the frame */
	gdouble          opacity;      /* 0..1 */
	gdouble          t0, t1;       /* shown from t0 to t1 seconds; t1 <= 0: to the end */
	GdkPixbuf       *orig;         /* the picture as loaded */
	cairo_surface_t *surf;         /* scaled for the last width drawn */
	gint             surf_w;
} Logo;

static GPtrArray *logos = NULL;
static img_window_struct *G = NULL;

static void
logo_free( Logo *l )
{
	if( ! l )
		return;
	g_free( l->path );
	if( l->orig )
		g_object_unref( l->orig );
	if( l->surf )
		cairo_surface_destroy( l->surf );
	g_free( l );
}

static void
ensure( void )
{
	if( ! logos )
		logos = g_ptr_array_new_with_free_func( (GDestroyNotify)logo_free );
}

gint
img_logos_count( void )
{
	return( logos ? (gint)logos->len : 0 );
}

static Logo *
nth( gint i )
{
	return( logos && i >= 0 && i < (gint)logos->len ? g_ptr_array_index( logos, i ) : NULL );
}

static gboolean
load_picture( Logo *l )
{
	if( l->orig )
		return( TRUE );
	if( l->path )
	{
		GdkPixbuf *p = gdk_pixbuf_new_from_file( l->path, NULL );
		if( p )
		{
			l->orig = gdk_pixbuf_apply_embedded_orientation( p );
			g_object_unref( p );
		}
	}
	return( l->orig != NULL );
}

static gdouble
aspect( Logo *l )      /* height / width */
{
	if( ! load_picture( l ) )
		return( 1.0 );
	return( (gdouble)gdk_pixbuf_get_height( l->orig ) / MAX( 1, gdk_pixbuf_get_width( l->orig ) ) );
}

static void
logos_changed( void );

void
img_logo_add( img_window_struct *img, const gchar *path )
{
	Logo *l = g_new0( Logo, 1 );
	gint  n;

	ensure();
	l->path = g_strdup( path );
	if( ! load_picture( l ) )
	{
		img_message( img, TRUE, _("Cannot open the picture %s\n"), path );
		logo_free( l );
		return;
	}
	/* a new logo starts in the top-left corner, each one a little lower */
	n = logos->len;
	l->w = 0.16;
	l->x = 0.04;
	l->y = 0.05 + 0.06 * ( n % 6 );
	l->opacity = 0.9;
	g_ptr_array_add( logos, l );
	img_canvas_select( IMG_CANVAS_LOGO, logos->len - 1 );
	img_taint_project( img );
	logos_changed();
	img_logos_panel_select( logos->len - 1 );
	gtk_widget_queue_draw( img->image_area );
}

void
img_logo_remove( img_window_struct *img, gint i )
{
	if( ! nth( i ) )
		return;
	g_ptr_array_remove_index( logos, i );
	img_canvas_deselect();
	img_taint_project( img );
	logos_changed();
	gtk_widget_queue_draw( img->image_area );
}

void
img_logos_clear( void )
{
	if( logos )
		g_ptr_array_set_size( logos, 0 );
	img_brand_geom_reset();
	logos_changed();
}

void
img_logo_set_rect( gint i, gdouble W, gdouble H, gdouble x, gdouble y, gdouble w )
{
	Logo *l = nth( i );

	if( ! l || W < 1 || H < 1 )
		return;
	l->w = CLAMP( w / W, 0.02, 1.0 );
	l->x = CLAMP( x / W, -l->w * 0.9, 0.98 );
	l->y = CLAMP( y / H, -0.5, 0.98 );
}

/* The picture at @lw pixels wide, made once per width */
static cairo_surface_t *
scaled( Logo *l, gint lw )
{
	GdkPixbuf *sc;
	gint       lh;

	lw = MAX( 4, lw );
	if( l->surf && l->surf_w == lw )
		return( l->surf );
	if( ! load_picture( l ) )
		return( NULL );
	if( l->surf )
		cairo_surface_destroy( l->surf );
	l->surf = NULL;
	lh = MAX( 1, (gint)lround( lw * aspect( l ) ) );
	sc = gdk_pixbuf_scale_simple( l->orig, lw, lh, GDK_INTERP_HYPER );
	if( sc )
	{
		cairo_t *c;
		l->surf = cairo_image_surface_create( CAIRO_FORMAT_ARGB32, lw, lh );
		c = cairo_create( l->surf );
		gdk_cairo_set_source_pixbuf( c, sc, 0, 0 );
		cairo_paint( c );
		cairo_destroy( c );
		g_object_unref( sc );
		l->surf_w = lw;
	}
	return( l->surf );
}

void
img_logos_draw( cairo_t *cr, gint w, gint h, gdouble t )
{
	guint i;

	img_brand_draw_logo( cr, w, h );
	for( i = 0; logos && i < logos->len; i++ )
	{
		Logo *l = g_ptr_array_index( logos, i );
		cairo_surface_t *s;
		gdouble a = l->opacity, x, y;

		if( t >= 0 && ( t < l->t0 || ( l->t1 > 0 && t >= l->t1 ) ) )
			continue;
		if( ! ( s = scaled( l, (gint)lround( l->w * w ) ) ) )
			continue;
		x = l->x * w;
		y = l->y * h;
		cairo_save( cr );
		cairo_set_source_surface( cr, s, x, y );
		cairo_paint_with_alpha( cr, a );
		cairo_restore( cr );
		if( img_canvas_collecting() )
			img_canvas_add( IMG_CANVAS_LOGO, i, x, y, cairo_image_surface_get_width( s ),
							cairo_image_surface_get_height( s ), TRUE );
	}
}

void
img_logos_save( GKeyFile *kf )
{
	guint i;

	img_brand_geom_save( kf );
	if( ! logos || logos->len == 0 )
		return;
	g_key_file_set_integer( kf, "logos", "number", logos->len );
	for( i = 0; i < logos->len; i++ )
	{
		Logo   *l = g_ptr_array_index( logos, i );
		gchar  *g = g_strdup_printf( "logo %u", i + 1 );
		gdouble place[3] = { l->x, l->y, l->w };

		g_key_file_set_string( kf, g, "file", l->path ? l->path : "" );
		g_key_file_set_double_list( kf, g, "place", place, 3 );
		g_key_file_set_double( kf, g, "opacity", l->opacity );
		if( l->t0 > 0 )
			g_key_file_set_double( kf, g, "from", l->t0 );
		if( l->t1 > 0 )
			g_key_file_set_double( kf, g, "until", l->t1 );
		g_free( g );
	}
}

void
img_logos_load( GKeyFile *kf )
{
	gint i, n = g_key_file_get_integer( kf, "logos", "number", NULL );

	/* adds to what is there: "Import slideshow" keeps the logos of the
	 * open project (closing a project clears them) */
	ensure();
	img_brand_geom_load( kf );
	for( i = 1; i <= n; i++ )
	{
		gchar   *g = g_strdup_printf( "logo %d", i );
		Logo    *l = g_new0( Logo, 1 );
		gsize    pn = 0;
		gdouble *place = g_key_file_get_double_list( kf, g, "place", &pn, NULL );

		l->path = g_key_file_get_string( kf, g, "file", NULL );
		l->opacity = g_key_file_has_key( kf, g, "opacity", NULL ) ?
					 CLAMP( g_key_file_get_double( kf, g, "opacity", NULL ), 0.05, 1.0 ) : 0.9;
		l->t0 = g_key_file_get_double( kf, g, "from", NULL );
		l->t1 = g_key_file_get_double( kf, g, "until", NULL );
		if( place && pn == 3 )
		{
			l->x = place[0];
			l->y = place[1];
			l->w = CLAMP( place[2], 0.02, 1.0 );
		}
		else
		{
			l->x = 0.04; l->y = 0.05; l->w = 0.16;
		}
		g_free( place );
		g_free( g );
		if( G && l->path && ! g_file_test( l->path, G_FILE_TEST_EXISTS ) )
			img_message( G, TRUE, _("Logo %d: the file %s is missing\n"), i, l->path );
		g_ptr_array_add( logos, l );
	}
	logos_changed();
}

/* ---- the list in the Effects tab -------------------------------------------- */

static GtkWidget *list = NULL;
static gboolean   updating = FALSE;

static void
row_opacity( GtkRange *r, gpointer data )
{
	Logo *l = nth( GPOINTER_TO_INT( data ) );
	if( updating || ! l )
		return;
	l->opacity = gtk_range_get_value( r ) / 100.0;
	img_taint_project( G );
	gtk_widget_queue_draw( G->image_area );
}

static void
row_from( GtkSpinButton *sb, gpointer data )
{
	Logo *l = nth( GPOINTER_TO_INT( data ) );
	if( updating || ! l )
		return;
	l->t0 = gtk_spin_button_get_value( sb );
	img_taint_project( G );
}

static void
row_until( GtkSpinButton *sb, gpointer data )
{
	Logo *l = nth( GPOINTER_TO_INT( data ) );
	if( updating || ! l )
		return;
	l->t1 = gtk_spin_button_get_value( sb );
	img_taint_project( G );
}

static gboolean
remove_later( gpointer data )
{
	img_logo_remove( G, GPOINTER_TO_INT( data ) );
	return( G_SOURCE_REMOVE );
}

static void
row_remove( GtkButton *b, gpointer data )
{
	(void)b;
	/* the row holding this button is rebuilt: not while its signal runs */
	g_idle_add( remove_later, data );
}

static void
row_selected( GtkListBox *box, GtkListBoxRow *row, gpointer d )
{
	(void)box; (void)d;
	if( updating || ! row )
		return;
	img_canvas_select( IMG_CANVAS_LOGO, gtk_list_box_row_get_index( row ) );
	gtk_widget_queue_draw( G->image_area );
}

static GtkWidget *
make_row( gint i )
{
	Logo      *l = nth( i );
	GtkWidget *row = gtk_list_box_row_new(), *box = gtk_box_new( GTK_ORIENTATION_VERTICAL, 4 );
	GtkWidget *top = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 8 ), *bottom = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 6 );
	GtkWidget *pic, *name, *rm, *op, *from, *until;
	gchar     *base = l->path ? g_path_get_basename( l->path ) : g_strdup( "?" );

	if( load_picture( l ) )
	{
		gint pw = 40, ph = MAX( 1, (gint)lround( 40 * aspect( l ) ) );
		GdkPixbuf *sm;
		GdkTexture *tex;
		if( ph > 28 ) { ph = 28; pw = MAX( 1, (gint)lround( 28 / aspect( l ) ) ); }
		sm = gdk_pixbuf_scale_simple( l->orig, pw, ph, GDK_INTERP_BILINEAR );
		tex = gdk_texture_new_for_pixbuf( sm );
		pic = gtk_picture_new_for_paintable( GDK_PAINTABLE( tex ) );
		gtk_picture_set_can_shrink( GTK_PICTURE( pic ), FALSE );
		g_object_unref( tex );
		g_object_unref( sm );
	}
	else
		pic = gtk_image_new_from_icon_name( "image-missing" );
	gtk_widget_set_size_request( pic, 40, 28 );

	name = gtk_label_new( base );
	gtk_label_set_ellipsize( GTK_LABEL( name ), PANGO_ELLIPSIZE_MIDDLE );
	gtk_label_set_xalign( GTK_LABEL( name ), 0 );
	gtk_widget_set_hexpand( name, TRUE );
	gtk_widget_set_tooltip_text( name, l->path );
	rm = gtk_button_new_with_label( "×" );
	gtk_widget_set_tooltip_text( rm, _("Remove this logo") );
	g_signal_connect( rm, "clicked", G_CALLBACK( row_remove ), GINT_TO_POINTER( i ) );
	gtk_box_append( GTK_BOX( top ), pic );
	gtk_box_append( GTK_BOX( top ), name );
	gtk_box_append( GTK_BOX( top ), rm );

	op = gtk_scale_new_with_range( GTK_ORIENTATION_HORIZONTAL, 5, 100, 5 );
	gtk_scale_set_draw_value( GTK_SCALE( op ), FALSE );
	gtk_range_set_value( GTK_RANGE( op ), l->opacity * 100 );
	gtk_widget_set_hexpand( op, TRUE );
	gtk_widget_set_tooltip_text( op, _("Opacity") );
	g_signal_connect( op, "value-changed", G_CALLBACK( row_opacity ), GINT_TO_POINTER( i ) );
	from = gtk_spin_button_new_with_range( 0, 36000, 0.5 );
	gtk_spin_button_set_digits( GTK_SPIN_BUTTON( from ), 1 );
	gtk_spin_button_set_value( GTK_SPIN_BUTTON( from ), l->t0 );
	gtk_widget_set_tooltip_text( from, _("Shown from this moment of the video (seconds)") );
	g_signal_connect( from, "value-changed", G_CALLBACK( row_from ), GINT_TO_POINTER( i ) );
	until = gtk_spin_button_new_with_range( 0, 36000, 0.5 );
	gtk_spin_button_set_digits( GTK_SPIN_BUTTON( until ), 1 );
	gtk_spin_button_set_value( GTK_SPIN_BUTTON( until ), l->t1 );
	gtk_widget_set_tooltip_text( until, _("Until this moment (seconds); 0 = until the end") );
	g_signal_connect( until, "value-changed", G_CALLBACK( row_until ), GINT_TO_POINTER( i ) );
	gtk_box_append( GTK_BOX( bottom ), gtk_label_new( _("Opacity") ) );
	gtk_box_append( GTK_BOX( bottom ), op );
	gtk_box_append( GTK_BOX( bottom ), gtk_label_new( _("From") ) );
	gtk_box_append( GTK_BOX( bottom ), from );
	gtk_box_append( GTK_BOX( bottom ), gtk_label_new( _("to") ) );
	gtk_box_append( GTK_BOX( bottom ), until );

	gtk_box_append( GTK_BOX( box ), top );
	gtk_box_append( GTK_BOX( box ), bottom );
	gtk_widget_set_margin_top( box, 4 );
	gtk_widget_set_margin_bottom( box, 4 );
	gtk_widget_set_margin_start( box, 4 );
	gtk_widget_set_margin_end( box, 4 );
	gtk_list_box_row_set_child( GTK_LIST_BOX_ROW( row ), box );
	g_free( base );
	return( row );
}

static void
logos_changed( void )
{
	img_logos_panel_refresh();
}

void
img_logos_panel_refresh( void )
{
	GtkWidget *c;
	gint i;
	ImgCanvasKind k;
	gint sel = -1;

	if( ! list )
		return;
	updating = TRUE;
	while( ( c = gtk_widget_get_first_child( list ) ) )
		gtk_list_box_remove( GTK_LIST_BOX( list ), c );
	for( i = 0; i < img_logos_count(); i++ )
		gtk_list_box_append( GTK_LIST_BOX( list ), make_row( i ) );
	if( img_canvas_selected( &k, &sel ) && k == IMG_CANVAS_LOGO && sel >= 0 )
	{
		GtkListBoxRow *r = gtk_list_box_get_row_at_index( GTK_LIST_BOX( list ), sel );
		if( r )
			gtk_list_box_select_row( GTK_LIST_BOX( list ), r );
	}
	updating = FALSE;
}

void
img_logos_panel_select( gint i )
{
	GtkListBoxRow *r;

	if( ! list )
		return;
	updating = TRUE;
	r = gtk_list_box_get_row_at_index( GTK_LIST_BOX( list ), i );
	if( r )
		gtk_list_box_select_row( GTK_LIST_BOX( list ), r );
	updating = FALSE;
}

static void
add_clicked( GtkButton *b, img_window_struct *img )
{
	GtkWidget     *dlg;
	GtkFileFilter *f;
	GSList        *files = NULL, *l;
	(void)b;

	dlg = gtk_file_chooser_dialog_new( _("Choose logos (PNG with transparency works best)"),
									   GTK_WINDOW( img->photeko_window ), GTK_FILE_CHOOSER_ACTION_OPEN,
									   _("_Cancel"), GTK_RESPONSE_CANCEL, _("_Open"), GTK_RESPONSE_ACCEPT, NULL );
	f = gtk_file_filter_new();
	gtk_file_filter_set_name( f, _("Pictures") );
	gtk_file_filter_add_pixbuf_formats( f );
	gtk_file_chooser_add_filter( GTK_FILE_CHOOSER( dlg ), f );
	gtk_file_chooser_set_select_multiple( GTK_FILE_CHOOSER( dlg ), TRUE );
	if( img->current_dir )
		gtk_file_chooser_set_current_folder( GTK_FILE_CHOOSER( dlg ), img->current_dir );
	if( gtk_dialog_run( GTK_DIALOG( dlg ) ) == GTK_RESPONSE_ACCEPT )
		files = gtk_file_chooser_get_filenames( GTK_FILE_CHOOSER( dlg ) );
	gtk_widget_destroy( dlg );
	for( l = files; l; l = l->next )
		img_logo_add( img, l->data );
	g_slist_free_full( files, g_free );
}

GtkWidget *
img_logos_panel_new( img_window_struct *img )
{
	GtkWidget *box = gtk_box_new( GTK_ORIENTATION_VERTICAL, 6 );
	GtkWidget *hint, *add, *empty;

	G = img;
	hint = gtk_label_new( _("More logos (sponsors, partners, a seal...). Drag them in the preview to place them and pull a corner to resize; Shift turns off snapping, arrow keys nudge.") );
	gtk_label_set_wrap( GTK_LABEL( hint ), TRUE );
	gtk_label_set_xalign( GTK_LABEL( hint ), 0 );
	gtk_widget_add_css_class( hint, "dim-label" );
	gtk_box_append( GTK_BOX( box ), hint );

	list = gtk_list_box_new();
	gtk_list_box_set_selection_mode( GTK_LIST_BOX( list ), GTK_SELECTION_SINGLE );
	empty = gtk_label_new( _("No other logo.") );
	gtk_widget_add_css_class( empty, "dim-label" );
	gtk_list_box_set_placeholder( GTK_LIST_BOX( list ), empty );
	g_signal_connect( list, "row-selected", G_CALLBACK( row_selected ), NULL );
	gtk_box_append( GTK_BOX( box ), list );

	add = gtk_button_new_with_label( _("Add logo...") );
	g_signal_connect( add, "clicked", G_CALLBACK( add_clicked ), img );
	gtk_box_append( GTK_BOX( box ), add );
	img_logos_panel_refresh();
	return( box );
}
