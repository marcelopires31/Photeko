/*
 * Photeko - brand kit
 */
#include <math.h>
#include <string.h>
#include <glib/gi18n.h>
#include <glib/gstdio.h>
#include "brand.h"
#include "support.h"
#include "callbacks.h"
#include "canvas.h"

typedef struct
{
	gchar   *logo;
	gint     corner;        /* 0 top left, 1 top right, 2 bottom left, 3 bottom right */
	gint     size;          /* % of the frame width */
	gint     opacity;       /* % */
	gdouble  accent[3];
	gboolean accent_set;
	gchar   *font;          /* family or NULL */
	gboolean use_in_templates;
} Brand;

static Brand    brand = { NULL, 3, 14, 90, { 1, 0.76, 0.04 }, FALSE, NULL, TRUE };
static gboolean brand_loaded = FALSE;
static gboolean brand_show = FALSE;

/* Place of the logo in this project, when it was dragged in the preview:
 * top-left corner and width, as fractions of the frame (else: the corner
 * and size of the kit) */
static gboolean brand_geom = FALSE;
static gdouble  brand_gx, brand_gy, brand_gw;

/* scaled logo cache */
static GdkPixbuf *logo_orig = NULL;
static gchar     *logo_orig_path = NULL;
static cairo_surface_t *logo_surf = NULL;
static gint       logo_surf_w = 0;

static gchar *
brand_file( void )
{
	return( g_build_filename( g_get_user_config_dir(), "photeko", "brand.ini", NULL ) );
}

static void
brand_load( void )
{
	GKeyFile *kf;
	gchar    *f;

	if( brand_loaded )
		return;
	brand_loaded = TRUE;
	f = brand_file();
	kf = g_key_file_new();
	if( g_key_file_load_from_file( kf, f, G_KEY_FILE_NONE, NULL ) )
	{
		gdouble *c; gsize n;

		g_free( brand.logo );
		brand.logo = g_key_file_get_string( kf, "brand", "logo", NULL );
		if( brand.logo && ! *brand.logo ) { g_free( brand.logo ); brand.logo = NULL; }
		if( g_key_file_has_key( kf, "brand", "corner", NULL ) )
			brand.corner = CLAMP( g_key_file_get_integer( kf, "brand", "corner", NULL ), 0, 3 );
		if( g_key_file_has_key( kf, "brand", "size", NULL ) )
			brand.size = CLAMP( g_key_file_get_integer( kf, "brand", "size", NULL ), 3, 50 );
		if( g_key_file_has_key( kf, "brand", "opacity", NULL ) )
			brand.opacity = CLAMP( g_key_file_get_integer( kf, "brand", "opacity", NULL ), 5, 100 );
		c = g_key_file_get_double_list( kf, "brand", "accent", &n, NULL );
		if( c && n == 3 )
		{
			memcpy( brand.accent, c, sizeof( brand.accent ) );
			brand.accent_set = TRUE;
		}
		g_free( c );
		g_free( brand.font );
		brand.font = g_key_file_get_string( kf, "brand", "font", NULL );
		if( brand.font && ! *brand.font ) { g_free( brand.font ); brand.font = NULL; }
		if( g_key_file_has_key( kf, "brand", "use in templates", NULL ) )
			brand.use_in_templates = g_key_file_get_boolean( kf, "brand", "use in templates", NULL );
	}
	g_key_file_free( kf );
	g_free( f );
}

static void
brand_save( void )
{
	GKeyFile *kf = g_key_file_new();
	gchar    *f = brand_file(), *dir = g_path_get_dirname( f ), *data;

	g_key_file_set_string( kf, "brand", "logo", brand.logo ? brand.logo : "" );
	g_key_file_set_integer( kf, "brand", "corner", brand.corner );
	g_key_file_set_integer( kf, "brand", "size", brand.size );
	g_key_file_set_integer( kf, "brand", "opacity", brand.opacity );
	if( brand.accent_set )
		g_key_file_set_double_list( kf, "brand", "accent", brand.accent, 3 );
	g_key_file_set_string( kf, "brand", "font", brand.font ? brand.font : "" );
	g_key_file_set_boolean( kf, "brand", "use in templates", brand.use_in_templates );
	g_mkdir_with_parents( dir, 0755 );
	data = g_key_file_to_data( kf, NULL, NULL );
	g_file_set_contents( f, data, -1, NULL );
	g_free( data ); g_free( dir ); g_free( f );
	g_key_file_free( kf );
}

gboolean
img_brand_get_show( void )
{
	return( brand_show );
}

void
img_brand_set_show( gboolean on )
{
	brand_show = on;
	img_brand_quick_update();
}

void
img_brand_apply_to_slide( slide_struct *slide )
{
	brand_load();
	if( ! brand.use_in_templates )
		return;
	if( brand.accent_set && ! slide->tpl_color_set )
	{
		memcpy( slide->tpl_color, brand.accent, sizeof( brand.accent ) );
		slide->tpl_color_set = TRUE;
	}
	if( brand.font && ! slide->tpl_font )
		slide->tpl_font = g_strdup( brand.font );
}

/* ---- drawing -------------------------------------------------------------- */

static void
logo_prepare( gint lw )
{
	gint       lh;
	GdkPixbuf *sc;

	if( g_strcmp0( logo_orig_path, brand.logo ) )
	{
		if( logo_orig ) g_object_unref( logo_orig );
		logo_orig = NULL;
		g_free( logo_orig_path );
		logo_orig_path = g_strdup( brand.logo );
		if( brand.logo )
			logo_orig = gdk_pixbuf_new_from_file( brand.logo, NULL );
		if( logo_surf ) cairo_surface_destroy( logo_surf );
		logo_surf = NULL;
	}
	if( ! logo_orig )
		return;
	lw = MAX( 8, lw );
	if( logo_surf && logo_surf_w == lw )
		return;
	if( logo_surf ) cairo_surface_destroy( logo_surf );
	logo_surf = NULL;
	lh = MAX( 1, (gint)( (gdouble)lw * gdk_pixbuf_get_height( logo_orig ) / gdk_pixbuf_get_width( logo_orig ) ) );
	sc = gdk_pixbuf_scale_simple( logo_orig, lw, lh, GDK_INTERP_HYPER );
	if( sc )
	{
		cairo_t *c;
		logo_surf = cairo_image_surface_create( CAIRO_FORMAT_ARGB32, lw, lh );
		c = cairo_create( logo_surf );
		gdk_cairo_set_source_pixbuf( c, sc, 0, 0 );
		cairo_paint( c );
		cairo_destroy( c );
		g_object_unref( sc );
		logo_surf_w = lw;
	}
}

/* Where the logo goes on a w x h frame; FALSE when it is not shown */
static gboolean
logo_rect( gint w, gint h, gdouble *x, gdouble *y, gdouble *lw, gdouble *lh )
{
	gdouble m;

	if( ! brand_show || w < 16 || h < 16 )
		return( FALSE );
	brand_load();
	if( ! brand.logo )
		return( FALSE );
	logo_prepare( brand_geom ? (gint)lround( brand_gw * w ) : (gint)( w * brand.size / 100.0 ) );
	if( ! logo_surf )
		return( FALSE );
	*lw = cairo_image_surface_get_width( logo_surf );
	*lh = cairo_image_surface_get_height( logo_surf );
	if( brand_geom )
	{
		*x = brand_gx * w;
		*y = brand_gy * h;
		return( TRUE );
	}
	if( *lh > h * 0.3 )
		return( FALSE );
	m = MIN( w, h ) * 0.04;
	*x = ( brand.corner & 1 ) ? w - *lw - m : m;
	*y = ( brand.corner & 2 ) ? h - *lh - m : m;
	return( TRUE );
}

void
img_brand_draw_logo( cairo_t *cr, gint w, gint h )
{
	gdouble x, y, lw, lh;

	if( ! logo_rect( w, h, &x, &y, &lw, &lh ) )
		return;
	cairo_save( cr );
	cairo_set_source_surface( cr, logo_surf, x, y );
	cairo_paint_with_alpha( cr, brand.opacity / 100.0 );
	cairo_restore( cr );
	if( img_canvas_collecting() )
		img_canvas_add( IMG_CANVAS_BRAND, 0, x, y, lw, lh, TRUE );
}

void
img_brand_logo_set_rect( gdouble W, gdouble H, gdouble x, gdouble y, gdouble w )
{
	if( W < 1 || H < 1 )
		return;
	brand_geom = TRUE;
	brand_gw = CLAMP( w / W, 0.02, 1.0 );
	brand_gx = CLAMP( x / W, -brand_gw * 0.9, 0.98 );
	brand_gy = CLAMP( y / H, -0.5, 0.98 );
}

void
img_brand_geom_reset( void )
{
	brand_geom = FALSE;
}

void
img_brand_geom_save( GKeyFile *kf )
{
	if( brand_geom )
	{
		gdouble v[3] = { brand_gx, brand_gy, brand_gw };
		g_key_file_set_double_list( kf, "logos", "brand place", v, 3 );
	}
}

void
img_brand_geom_load( GKeyFile *kf )
{
	gsize    n = 0;
	gdouble *v = g_key_file_get_double_list( kf, "logos", "brand place", &n, NULL );

	if( v && n == 3 )
	{
		brand_geom = TRUE;
		brand_gx = v[0];
		brand_gy = v[1];
		brand_gw = CLAMP( v[2], 0.02, 1.0 );
	}
	g_free( v );
}

gdouble
img_brand_opacity( void )
{
	brand_load();
	return( brand.opacity / 100.0 );
}

/* ---- dialog --------------------------------------------------------------- */

typedef struct
{
	img_window_struct *img;
	GtkWidget *logo_btn, *corner, *size, *opacity, *accent, *font, *use_tpl, *show;
	gchar     *logo;
} Dlg;

static void
dlg_update_logo_label( Dlg *d )
{
	gchar *base = d->logo ? g_path_get_basename( d->logo ) : NULL;

	gtk_button_set_label( GTK_BUTTON( d->logo_btn ), base ? base : _("Choose a logo...") );
	g_free( base );
}

static void
dlg_choose_logo( GtkButton *b, Dlg *d )
{
	GtkWidget     *fc;
	GtkFileFilter *f;
	(void)b;

	fc = gtk_file_chooser_dialog_new( _("Choose a logo"), GTK_WINDOW( d->img->photeko_window ),
									  GTK_FILE_CHOOSER_ACTION_OPEN,
									  "_Cancel", GTK_RESPONSE_CANCEL,
									  "_Open", GTK_RESPONSE_ACCEPT, NULL );
	f = gtk_file_filter_new();
	gtk_file_filter_set_name( f, _("Images (PNG with transparency works best)") );
	gtk_file_filter_add_mime_type( f, "image/*" );
	gtk_file_chooser_add_filter( GTK_FILE_CHOOSER( fc ), f );
	if( gtk_dialog_run( GTK_DIALOG( fc ) ) == GTK_RESPONSE_ACCEPT )
	{
		g_free( d->logo );
		d->logo = gtk_file_chooser_get_filename( GTK_FILE_CHOOSER( fc ) );
		dlg_update_logo_label( d );
	}
	gtk_widget_destroy( fc );
}

static void
dlg_clear_logo( GtkButton *b, Dlg *d )
{
	(void)b;
	g_free( d->logo );
	d->logo = NULL;
	dlg_update_logo_label( d );
}

static GtkWidget *
dlg_row( GtkWidget *box, const gchar *label, GtkWidget *w )
{
	GtkWidget *row = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 8 );
	GtkWidget *l = gtk_label_new( label );

	gtk_label_set_xalign( GTK_LABEL( l ), 0 );
	gtk_widget_set_size_request( l, 110, -1 );
	gtk_box_pack_start( GTK_BOX( row ), l, FALSE, FALSE, 0 );
	gtk_widget_set_hexpand( w, TRUE );
	gtk_box_pack_start( GTK_BOX( row ), w, TRUE, TRUE, 0 );
	gtk_box_pack_start( GTK_BOX( box ), row, FALSE, FALSE, 0 );
	return( row );
}

void
img_brand_dialog( GtkMenuItem *item, img_window_struct *img )
{
	Dlg        d;
	GtkWidget *dlg, *box, *clear, *row;
	GtkListStore *st;
	GtkTreeIter   it;
	GdkColor      col;
	gint          i;
	const gchar  *corners[4] = { N_("Top left"), N_("Top right"), N_("Bottom left"), N_("Bottom right") };
	(void)item;

	brand_load();
	memset( &d, 0, sizeof( d ) );
	d.img = img;
	d.logo = g_strdup( brand.logo );

	dlg = gtk_dialog_new_with_buttons( _("Brand kit"), GTK_WINDOW( img->photeko_window ),
									   GTK_DIALOG_MODAL,
									   "_Cancel", GTK_RESPONSE_CANCEL,
									   "_Apply", GTK_RESPONSE_ACCEPT, NULL );
	gtk_dialog_set_default_response( GTK_DIALOG( dlg ), GTK_RESPONSE_ACCEPT );
	box = gtk_box_new( GTK_ORIENTATION_VERTICAL, 8 );
	gtk_widget_set_margin_start( box, 14 ); gtk_widget_set_margin_end( box, 14 );
	gtk_widget_set_margin_top( box, 14 ); gtk_widget_set_margin_bottom( box, 6 );
	gtk_box_pack_start( GTK_BOX( gtk_dialog_get_content_area( GTK_DIALOG( dlg ) ) ), box, TRUE, TRUE, 0 );

	d.show = gtk_check_button_new_with_label( _("Show the logo in this video") );
	gtk_check_button_set_active( GTK_CHECK_BUTTON( d.show ), brand_show );
	gtk_box_pack_start( GTK_BOX( box ), d.show, FALSE, FALSE, 0 );

	d.logo_btn = gtk_button_new_with_label( "" );
	g_signal_connect( d.logo_btn, "clicked", G_CALLBACK( dlg_choose_logo ), &d );
	clear = gtk_button_new_from_icon_name( "edit-clear-symbolic" );
	gtk_widget_set_tooltip_text( clear, _("Remove the logo") );
	g_signal_connect( clear, "clicked", G_CALLBACK( dlg_clear_logo ), &d );
	row = dlg_row( box, _("Logo:"), d.logo_btn );
	gtk_box_pack_start( GTK_BOX( row ), clear, FALSE, FALSE, 0 );
	dlg_update_logo_label( &d );

	d.corner = _gtk_combo_box_new_text( FALSE );
	st = GTK_LIST_STORE( gtk_combo_box_get_model( GTK_COMBO_BOX( d.corner ) ) );
	for( i = 0; i < 4; i++ )
	{
		gtk_list_store_append( st, &it );
		gtk_list_store_set( st, &it, 0, gettext( corners[i] ), -1 );
	}
	gtk_combo_box_set_active( GTK_COMBO_BOX( d.corner ), brand.corner );
	dlg_row( box, _("Position:"), d.corner );

	d.size = gtk_scale_new_with_range( GTK_ORIENTATION_HORIZONTAL, 4, 40, 1 );
	gtk_scale_set_digits( GTK_SCALE( d.size ), 0 );
	gtk_range_set_value( GTK_RANGE( d.size ), brand.size );
	dlg_row( box, _("Size (% of width):"), d.size );

	d.opacity = gtk_scale_new_with_range( GTK_ORIENTATION_HORIZONTAL, 10, 100, 1 );
	gtk_scale_set_digits( GTK_SCALE( d.opacity ), 0 );
	gtk_range_set_value( GTK_RANGE( d.opacity ), brand.opacity );
	dlg_row( box, _("Opacity (%):"), d.opacity );

	d.accent = gtk_color_button_new();
	col.red = brand.accent[0] * 65535; col.green = brand.accent[1] * 65535; col.blue = brand.accent[2] * 65535;
	gtk_color_button_set_color( GTK_COLOR_BUTTON( d.accent ), &col );
	dlg_row( box, _("Accent colour:"), d.accent );

	d.font = gtk_font_button_new();
	gtk_font_chooser_set_font( GTK_FONT_CHOOSER( d.font ), brand.font ? brand.font : "Sans 12" );
	dlg_row( box, _("Font:"), d.font );

	d.use_tpl = gtk_check_button_new_with_label( _("Use this colour and font in new title templates") );
	gtk_check_button_set_active( GTK_CHECK_BUTTON( d.use_tpl ), brand.use_in_templates );
	gtk_box_pack_start( GTK_BOX( box ), d.use_tpl, FALSE, FALSE, 0 );

	if( gtk_dialog_run( GTK_DIALOG( dlg ) ) == GTK_RESPONSE_ACCEPT )
	{
		PangoFontDescription *fd;
		const gchar *fam;
		gboolean     was = brand_show;

		g_free( brand.logo );
		brand.logo = d.logo; d.logo = NULL;
		{
			gint nc = gtk_combo_box_get_active( GTK_COMBO_BOX( d.corner ) );
			gint ns = (gint)gtk_range_get_value( GTK_RANGE( d.size ) );
			/* a new corner or size puts the logo back in its corner */
			if( nc != brand.corner || ns != brand.size )
				brand_geom = FALSE;
			brand.corner = nc;
			brand.size = ns;
		}
		brand.opacity = (gint)gtk_range_get_value( GTK_RANGE( d.opacity ) );
		gtk_color_button_get_color( GTK_COLOR_BUTTON( d.accent ), &col );
		brand.accent[0] = col.red / 65535.0; brand.accent[1] = col.green / 65535.0; brand.accent[2] = col.blue / 65535.0;
		brand.accent_set = TRUE;
		fd = pango_font_description_from_string( gtk_font_chooser_get_font( GTK_FONT_CHOOSER( d.font ) ) );
		fam = fd ? pango_font_description_get_family( fd ) : NULL;
		g_free( brand.font );
		brand.font = fam ? g_strdup( fam ) : NULL;
		if( fd ) pango_font_description_free( fd );
		brand.use_in_templates = gtk_check_button_get_active( GTK_CHECK_BUTTON( d.use_tpl ) );
		brand_show = gtk_check_button_get_active( GTK_CHECK_BUTTON( d.show ) ) && brand.logo;
		brand_save();
		if( logo_surf ) { cairo_surface_destroy( logo_surf ); logo_surf = NULL; }
		if( brand_show != was )
			img_taint_project( img );
		img_brand_quick_update();
		gtk_widget_queue_draw( img->image_area );
	}
	g_free( d.logo );
	gtk_widget_destroy( dlg );
}

/* ---- quick panel (Effects tab) -------------------------------------------- */

static GtkWidget *quick_check = NULL;
static gboolean   quick_updating = FALSE;

static void
quick_toggled( GtkCheckButton *c, img_window_struct *img )
{
	gboolean on = gtk_check_button_get_active( c );

	if( quick_updating )
		return;
	brand_load();
	if( on && ! brand.logo )
	{
		/* No logo yet: ask for it */
		quick_updating = TRUE;
		gtk_check_button_set_active( c, FALSE );
		quick_updating = FALSE;
		img_brand_dialog( NULL, img );
		quick_updating = TRUE;
		gtk_check_button_set_active( c, brand_show );
		quick_updating = FALSE;
		return;
	}
	brand_show = on;
	img_taint_project( img );
	gtk_widget_queue_draw( img->image_area );
}

static void
quick_dialog( GtkButton *b, img_window_struct *img )
{
	(void)b;
	img_brand_dialog( NULL, img );
	if( quick_check )
	{
		quick_updating = TRUE;
		gtk_check_button_set_active( GTK_CHECK_BUTTON( quick_check ), brand_show );
		quick_updating = FALSE;
	}
}

GtkWidget *
img_brand_quick_panel_new( img_window_struct *img )
{
	GtkWidget *box = gtk_box_new( GTK_ORIENTATION_VERTICAL, 6 );
	GtkWidget *b;

	quick_check = gtk_check_button_new_with_label( _("Show the logo in this video") );
	g_signal_connect( quick_check, "toggled", G_CALLBACK( quick_toggled ), img );
	gtk_box_append( GTK_BOX( box ), quick_check );
	b = gtk_button_new_with_label( _("Brand kit (logo, colour, font)...") );
	g_signal_connect( b, "clicked", G_CALLBACK( quick_dialog ), img );
	gtk_box_append( GTK_BOX( box ), b );
	return( box );
}

void
img_brand_quick_update( void )
{
	if( quick_check )
	{
		quick_updating = TRUE;
		gtk_check_button_set_active( GTK_CHECK_BUTTON( quick_check ), brand_show );
		quick_updating = FALSE;
	}
}
