/*
 * Photeko - welcome screen. See welcome.h
 */
#include <math.h>
#include <glib/gi18n.h>
#include "welcome.h"
#include "category.h"
#include "new_slideshow.h"
#include "transition-picker.h"
#include "template.h"
#include "gtk4-compat.h"

typedef struct
{
	GtkWidget *dialog;
	gint       cat;
	gint       preset;
	gint       result;
} Welcome;

static gchar *
config_path( void )
{
	return( g_build_filename( g_get_user_config_dir(), "photeko", "welcome.ini", NULL ) );
}

static gboolean
welcome_enabled( void )
{
	GKeyFile *kf = g_key_file_new();
	gchar    *path = config_path();
	gboolean  on = TRUE;

	if( g_key_file_load_from_file( kf, path, G_KEY_FILE_NONE, NULL ) &&
		g_key_file_has_key( kf, "welcome", "show", NULL ) )
		on = g_key_file_get_boolean( kf, "welcome", "show", NULL );
	g_free( path );
	g_key_file_free( kf );
	return( on );
}

static void
welcome_set_enabled( gboolean on )
{
	GKeyFile *kf = g_key_file_new();
	gchar    *path = config_path(), *dir, *data;

	g_key_file_set_boolean( kf, "welcome", "show", on );
	dir = g_path_get_dirname( path );
	g_mkdir_with_parents( dir, 0755 );
	data = g_key_file_to_data( kf, NULL, NULL );
	g_file_set_contents( path, data, -1, NULL );
	g_free( data ); g_free( dir ); g_free( path );
	g_key_file_free( kf );
}

static void
preset_clicked( GtkButton *button, Welcome *w )
{
	w->cat    = GPOINTER_TO_INT( g_object_get_data( G_OBJECT( button ), "cat" ) );
	w->preset = GPOINTER_TO_INT( g_object_get_data( G_OBJECT( button ), "preset" ) );
	w->result = IMG_WELCOME_NEW;
	gtk_dialog_response( GTK_DIALOG( w->dialog ), GTK_RESPONSE_ACCEPT );
}

static void
open_clicked( GtkButton *button, Welcome *w )
{
	(void)button;
	w->result = IMG_WELCOME_OPEN;
	gtk_dialog_response( GTK_DIALOG( w->dialog ), GTK_RESPONSE_ACCEPT );
}

static void
everything_clicked( GtkButton *button, Welcome *w )
{
	(void)button;
	w->cat = IMG_CAT_ALL;
	w->preset = 0;
	w->result = IMG_WELCOME_NEW;
	gtk_dialog_response( GTK_DIALOG( w->dialog ), GTK_RESPONSE_ACCEPT );
}

/* ---- look and feel ------------------------------------------------------ */

static gint64 t0 = 0;

static const gchar *css =
	".welcome { background: #120714; color: #f6ecf8; }"
	".welcome label { color: #f6ecf8; }"
	".welcome .dim { color: rgba(246,236,248,0.72); }"
	".welcome-title { font-size: 54px; font-weight: 800; color: #f2b8ff; letter-spacing: 1px; }"
	".welcome-tag { font-size: 19px; color: rgba(246,236,248,0.88); }"
	".welcome-ask { font-size: 22px; font-weight: 700; }"
	".welcome-more { background: none; border: none; box-shadow: none; padding: 6px 4px; font-size: 15px; color: #f2b8ff; }"
	".welcome-more:hover { background: rgba(255,255,255,0.10); }"
	".welcome-hint { font-size: 15px; }"
	".welcome-card { background: rgba(28,10,40,0.74); border-radius: 22px; padding: 20px;"
	"   border: 1px solid rgba(255,255,255,0.12); box-shadow: 0 8px 28px rgba(0,0,0,0.45); }"
	".welcome-card.social   { border-top: 4px solid #e040d0; }"
	".welcome-card.academic { border-top: 4px solid #9b6bff; }"
	".welcome-card.personal { border-top: 4px solid #ff8ac8; }"
	".welcome-cat { font-size: 26px; font-weight: 800; }"
	".welcome-preset { background: rgba(255,255,255,0.07); background-image: none; border-radius: 12px;"
	"   border: 1px solid rgba(255,255,255,0.14); box-shadow: none; padding: 8px 14px; margin: 2px 0;"
	"   transition: all 160ms ease; }"
	".welcome-preset:hover { background: rgba(255,255,255,0.16); box-shadow: 0 3px 12px rgba(0,0,0,0.4); }"
	".welcome-preset:active { background: rgba(255,255,255,0.24); }"
	".welcome-card.social   .welcome-preset:hover { border-color: #e040d0; }"
	".welcome-card.academic .welcome-preset:hover { border-color: #9b6bff; }"
	".welcome-card.personal .welcome-preset:hover { border-color: #ff8ac8; }"
	".welcome-name { font-weight: 700; font-size: 16px; }"
	".welcome-preset .dim { font-size: 14px; }"
	".welcome-link { background: rgba(255,255,255,0.10); background-image: none; color: #f6ecf8; border-radius: 22px;"
	"   border: 1px solid rgba(242,184,255,0.45); box-shadow: none; padding: 10px 24px; font-size: 15px; }"
	".welcome-link:hover { background: rgba(255,255,255,0.20); box-shadow: 0 3px 12px rgba(0,0,0,0.4); }"
	".welcome checkbutton, .welcome check { color: #f6ecf8; }\n.welcome checkbutton label { font-size: 15px; }";

static void
rounded( cairo_t *cr, gdouble x, gdouble y, gdouble w, gdouble h, gdouble r )
{
	cairo_new_sub_path( cr );
	cairo_arc( cr, x + w - r, y + r, r, -G_PI / 2, 0 );
	cairo_arc( cr, x + w - r, y + h - r, r, 0, G_PI / 2 );
	cairo_arc( cr, x + r, y + h - r, r, G_PI / 2, G_PI );
	cairo_arc( cr, x + r, y + r, r, G_PI, 3 * G_PI / 2 );
	cairo_close_path( cr );
}

/* A small "photo": sky, sun and hills. @k shifts the colours */
static void
draw_photo( cairo_t *cr, gdouble w, gdouble h, gint k, gdouble t )
{
	static const gdouble sky[4][2][3] = {
		{ { 0.95, 0.70, 1.00 }, { 0.45, 0.12, 0.62 } },
		{ { 1.00, 0.62, 0.90 }, { 0.55, 0.10, 0.50 } },
		{ { 0.85, 0.70, 1.00 }, { 0.30, 0.15, 0.60 } },
		{ { 1.00, 0.75, 0.85 }, { 0.60, 0.18, 0.45 } } };
	cairo_pattern_t *p = cairo_pattern_create_linear( 0, 0, 0, h );
	gdouble z = 1.0 + 0.10 * sin( t * 0.6 + k );      /* slow Ken Burns zoom */

	cairo_save( cr );
	rounded( cr, 0, 0, w, h, 4 );
	cairo_clip( cr );
	cairo_translate( cr, w / 2, h / 2 );
	cairo_scale( cr, z, z );
	cairo_translate( cr, -w / 2, -h / 2 );
	cairo_pattern_add_color_stop_rgb( p, 0, sky[k % 4][0][0], sky[k % 4][0][1], sky[k % 4][0][2] );
	cairo_pattern_add_color_stop_rgb( p, 1, sky[k % 4][1][0], sky[k % 4][1][1], sky[k % 4][1][2] );
	cairo_set_source( cr, p );
	cairo_paint( cr );
	cairo_pattern_destroy( p );
	cairo_set_source_rgba( cr, 1, 0.95, 0.75, 0.9 );                     /* sun */
	cairo_arc( cr, w * 0.68, h * 0.38, w * 0.11, 0, 2 * G_PI );
	cairo_fill( cr );
	cairo_set_source_rgba( cr, 0.05, 0.08, 0.2, 0.75 );                  /* hills */
	cairo_move_to( cr, -10, h * 0.72 );
	cairo_curve_to( cr, w * 0.25, h * 0.45, w * 0.5, h * 0.85, w + 10, h * 0.6 );
	cairo_line_to( cr, w + 10, h + 10 );
	cairo_line_to( cr, -10, h + 10 );
	cairo_fill( cr );
	cairo_restore( cr );
}

static void
bg_draw( GtkDrawingArea *area, cairo_t *cr, gint w, gint h, gpointer data )
{
	static const struct { gdouble x, size, speed, phase, rot; gint k; } ph[] = {
		{ 0.08, 150, 0.030, 0.00, -0.12, 0 }, { 0.30, 120, 0.040, 0.35, 0.10, 1 },
		{ 0.52, 170, 0.025, 0.62, -0.06, 2 }, { 0.74, 130, 0.036, 0.15, 0.14, 3 },
		{ 0.92, 160, 0.028, 0.80, -0.10, 1 }, { 0.18, 100, 0.045, 0.50, 0.08, 2 },
		{ 0.64, 110, 0.042, 0.92, -0.15, 0 } };
	gdouble t = ( g_get_monotonic_time() - t0 ) / 1e6, off;
	cairo_pattern_t *p;
	gint i;
	(void)area; (void)data;

	/* night-blue to violet backdrop */
	p = cairo_pattern_create_linear( 0, 0, w, h );
	cairo_pattern_add_color_stop_rgb( p, 0.0, 0.06, 0.02, 0.09 );   /* stage black */
	cairo_pattern_add_color_stop_rgb( p, 0.55, 0.20, 0.06, 0.28 );  /* deep purple */
	cairo_pattern_add_color_stop_rgb( p, 1.0, 0.42, 0.12, 0.50 );   /* magenta glow */
	cairo_set_source( cr, p );
	cairo_paint( cr );
	cairo_pattern_destroy( p );

	/* two slow coloured glows, like projector light */
	for( i = 0; i < 2; i++ )
	{
		gdouble cx = w * ( 0.25 + 0.5 * i + 0.10 * sin( t * 0.30 + i * 2 ) );
		gdouble cy = h * ( 0.30 + 0.40 * i + 0.10 * cos( t * 0.25 + i ) );
		p = cairo_pattern_create_radial( cx, cy, 0, cx, cy, w * 0.5 );
		if( i == 0 ) cairo_pattern_add_color_stop_rgba( p, 0, 0.85, 0.25, 0.90, 0.38 );
		else         cairo_pattern_add_color_stop_rgba( p, 0, 0.95, 0.65, 1.00, 0.26 );
		cairo_pattern_add_color_stop_rgba( p, 1, 0, 0, 0, 0 );
		cairo_set_source( cr, p );
		cairo_paint( cr );
		cairo_pattern_destroy( p );
	}

	/* photos drifting upward, fading in and out */
	for( i = 0; i < (gint)G_N_ELEMENTS( ph ); i++ )
	{
		gdouble prog = fmod( t * ph[i].speed + ph[i].phase, 1.0 );
		gdouble s = ph[i].size, ph_w = s, ph_h = s * 1.15;
		gdouble x = w * ph[i].x + 18 * sin( t * 0.5 + ph[i].phase * 6 );
		gdouble y = h * ( 1.15 - prog * 1.4 );
		gdouble alpha = 0.40 * sin( G_PI * prog );

		cairo_save( cr );
		cairo_translate( cr, x, y );
		cairo_rotate( cr, ph[i].rot + 0.05 * sin( t * 0.4 + ph[i].phase * 5 ) );
		cairo_translate( cr, -ph_w / 2, -ph_h / 2 );
		cairo_push_group( cr );
		cairo_set_source_rgba( cr, 0.05, 0.25, 0.5, 0.25 );                 /* shadow */
		rounded( cr, 4, 6, ph_w, ph_h, 6 );
		cairo_fill( cr );
		cairo_set_source_rgb( cr, 0.97, 0.97, 0.95 );                    /* print border */
		rounded( cr, 0, 0, ph_w, ph_h, 6 );
		cairo_fill( cr );
		cairo_translate( cr, 8, 8 );
		draw_photo( cr, ph_w - 16, ph_h - 34, ph[i].k, t + i );
		cairo_pop_group_to_source( cr );
		cairo_paint_with_alpha( cr, alpha );
		cairo_restore( cr );
	}

	/* a soft light leak sweeping across, now and then */
	off = fmod( t / 9.0, 1.5 ) - 0.25;
	p = cairo_pattern_create_linear( w * ( off - 0.2 ), 0, w * ( off + 0.2 ), h * 0.3 );
	cairo_pattern_add_color_stop_rgba( p, 0.0, 1, 1, 1, 0 );
	cairo_pattern_add_color_stop_rgba( p, 0.5, 1, 1, 1, 0.20 );
	cairo_pattern_add_color_stop_rgba( p, 1.0, 1, 1, 1, 0 );
	cairo_set_source( cr, p );
	cairo_paint( cr );
	cairo_pattern_destroy( p );

	/* film strips with sprocket holes, top (to the left) and bottom (to the right) */
	for( i = 0; i < 2; i++ )
	{
		gdouble by = i == 0 ? 0 : h - 30, shift = fmod( t * 36, 26 ), x;

		cairo_set_source_rgba( cr, 0.0, 0.0, 0.0, 0.50 );
		cairo_rectangle( cr, 0, by, w, 30 );
		cairo_fill( cr );
		cairo_set_source_rgba( cr, 0.95, 0.75, 1.0, 0.55 );
		for( x = -26; x < w + 26; x += 26 )
		{
			gdouble hx = x + ( i == 0 ? -shift : shift );
			rounded( cr, hx, by + 10, 14, 10, 3 );
			cairo_fill( cr );
		}
	}
}

static gboolean
bg_tick( GtkWidget *widget, GdkFrameClock *clock, gpointer data )
{
	(void)clock; (void)data;
	gtk_widget_queue_draw( widget );
	return( G_SOURCE_CONTINUE );
}

static void
logo_draw( GtkDrawingArea *area, cairo_t *cr, gint w, gint h, gpointer data )
{
	cairo_pattern_t *p = cairo_pattern_create_linear( 0, 0, w, h );
	(void)area; (void)data;

	cairo_pattern_add_color_stop_rgb( p, 0, 0.95, 0.40, 0.90 );
	cairo_pattern_add_color_stop_rgb( p, 1, 0.50, 0.20, 0.85 );
	cairo_set_source( cr, p );
	rounded( cr, 2, 2, w - 4, h - 4, 14 );
	cairo_fill( cr );
	cairo_pattern_destroy( p );
	cairo_set_source_rgba( cr, 1, 1, 1, 0.95 );                           /* play button */
	cairo_move_to( cr, w * 0.38, h * 0.28 );
	cairo_line_to( cr, w * 0.74, h * 0.5 );
	cairo_line_to( cr, w * 0.38, h * 0.72 );
	cairo_close_path( cr );
	cairo_fill( cr );
}

static void
more_clicked( GtkButton *b, gpointer d )
{
	GtkRevealer *r = g_object_get_data( G_OBJECT( b ), "rev" );
	gboolean     on = ! gtk_revealer_get_reveal_child( r );
	(void)d;

	gtk_revealer_set_reveal_child( r, on );
	gtk_button_set_label( b, on ? _("Fewer formats") : _("More formats") );
}

static GtkWidget *
make_card( Welcome *w, gint cat, gint preset )
{
	GtkWidget *button = gtk_button_new();
	GtkWidget *box = gtk_box_new( GTK_ORIENTATION_VERTICAL, 2 );
	GtkWidget *name = gtk_label_new( img_preset_name( preset ) );
	GtkWidget *info;
	gchar     *sum;

	img_preset_summary( preset, &sum );
	info = gtk_label_new( sum );
	g_free( sum );
	gtk_label_set_xalign( GTK_LABEL( name ), 0 );
	gtk_label_set_wrap( GTK_LABEL( name ), TRUE );
	gtk_label_set_max_width_chars( GTK_LABEL( name ), 40 );
	gtk_label_set_xalign( GTK_LABEL( info ), 0 );
	gtk_widget_add_css_class( info, "dim" );
	gtk_widget_add_css_class( name, "welcome-name" );
	gtk_widget_add_css_class( button, "welcome-preset" );
	gtk_box_pack_start( GTK_BOX( box ), name, FALSE, FALSE, 0 );
	gtk_box_pack_start( GTK_BOX( box ), info, FALSE, FALSE, 0 );
	gtk_container_add( GTK_CONTAINER( button ), box );
	g_object_set_data( G_OBJECT( button ), "cat", GINT_TO_POINTER( cat ) );
	g_object_set_data( G_OBJECT( button ), "preset", GINT_TO_POINTER( preset ) );
	g_signal_connect( button, "clicked", G_CALLBACK( preset_clicked ), w );
	return( button );
}

gint
img_welcome_run( img_window_struct *img )
{
	Welcome    w = { NULL, IMG_CAT_ALL, 0, IMG_WELCOME_QUIT };
	GtkWidget *dialog, *area, *vbox, *title, *sub, *cols, *foot, *check, *b;
	gint       cat, i, response;

	if( ! welcome_enabled() )
		return( IMG_WELCOME_NEW );   /* keep the defaults already set */

	{
		GtkCssProvider *prov = gtk_css_provider_new();
		gtk_css_provider_load_from_data( prov, css, -1 );
		gtk_style_context_add_provider_for_display( gdk_display_get_default(), GTK_STYLE_PROVIDER( prov ),
													GTK_STYLE_PROVIDER_PRIORITY_APPLICATION );
		g_object_unref( prov );
	}
	t0 = g_get_monotonic_time();

	dialog = gtk_dialog_new_with_buttons( _("Welcome to Photeko"), NULL, 0, NULL, NULL );
	w.dialog = dialog;
	gtk_widget_add_css_class( dialog, "welcome" );
	{
		/* never taller than the screen (the title bar and the dock take some room) */
		gint dw = 1280, dh = 820;
		GListModel *mons = gdk_display_get_monitors( gdk_display_get_default() );
		GdkMonitor *mon = mons ? g_list_model_get_item( mons, 0 ) : NULL;

		if( mon )
		{
			GdkRectangle geo;
			gdk_monitor_get_geometry( mon, &geo );
			dw = MIN( dw, MAX( 640, geo.width - 60 ) );
			dh = MIN( dh, MAX( 480, geo.height - 130 ) );
			g_object_unref( mon );
		}
		gtk_window_set_default_size( GTK_WINDOW( dialog ), dw, dh );
		gtk_window_set_resizable( GTK_WINDOW( dialog ), TRUE );
	}
	area = gtk_dialog_get_content_area( GTK_DIALOG( dialog ) );

	/* animated background with the content on top */
	{
		GtkWidget *overlay = gtk_overlay_new();
		GtkWidget *bg = gtk_drawing_area_new();

		gtk_drawing_area_set_draw_func( GTK_DRAWING_AREA( bg ), bg_draw, NULL, NULL );
		gtk_widget_add_tick_callback( bg, bg_tick, NULL, NULL );
		gtk_widget_set_hexpand( overlay, TRUE );
		gtk_widget_set_vexpand( overlay, TRUE );
		gtk_overlay_set_child( GTK_OVERLAY( overlay ), bg );

		vbox = gtk_box_new( GTK_ORIENTATION_VERTICAL, 10 );
		gtk_widget_set_margin_top( vbox, 34 );
		gtk_widget_set_margin_bottom( vbox, 50 );
		gtk_widget_set_margin_start( vbox, 30 );
		gtk_widget_set_margin_end( vbox, 30 );
		gtk_overlay_add_overlay( GTK_OVERLAY( overlay ), vbox );
		gtk_overlay_set_measure_overlay( GTK_OVERLAY( overlay ), vbox, TRUE );
		gtk_box_pack_start( GTK_BOX( area ), overlay, TRUE, TRUE, 0 );
	}

	/* header: logo, name and tagline */
	{
		GtkWidget *head = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 14 );
		GtkWidget *logo = gtk_drawing_area_new();
		GtkWidget *tb = gtk_box_new( GTK_ORIENTATION_VERTICAL, 0 );

		gtk_drawing_area_set_content_width( GTK_DRAWING_AREA( logo ), 60 );
		gtk_drawing_area_set_content_height( GTK_DRAWING_AREA( logo ), 60 );
		gtk_drawing_area_set_draw_func( GTK_DRAWING_AREA( logo ), logo_draw, NULL, NULL );
		gtk_widget_set_valign( logo, GTK_ALIGN_CENTER );
		title = gtk_label_new( "Photeko" );
		gtk_widget_add_css_class( title, "welcome-title" );
		gtk_label_set_xalign( GTK_LABEL( title ), 0 );
		sub = gtk_label_new( _("Turn your photos into videos with music, motion and style.") );
		gtk_widget_add_css_class( sub, "welcome-tag" );
		gtk_label_set_xalign( GTK_LABEL( sub ), 0 );
		gtk_box_pack_start( GTK_BOX( tb ), title, FALSE, FALSE, 0 );
		gtk_box_pack_start( GTK_BOX( tb ), sub, FALSE, FALSE, 0 );
		gtk_box_pack_start( GTK_BOX( head ), logo, FALSE, FALSE, 0 );
		gtk_box_pack_start( GTK_BOX( head ), tb, FALSE, FALSE, 0 );
		gtk_box_pack_start( GTK_BOX( vbox ), head, FALSE, FALSE, 0 );
	}
	sub = gtk_label_new( _("What kind of video do you want to create?") );
	gtk_label_set_xalign( GTK_LABEL( sub ), 0 );
	gtk_widget_add_css_class( sub, "welcome-ask" );
	gtk_widget_set_margin_top( sub, 10 );
	gtk_widget_set_margin_bottom( sub, 6 );
	gtk_widget_set_tooltip_text( sub, _("Pick one and the editor opens already set up; you can change everything later in Video properties.") );
	gtk_box_pack_start( GTK_BOX( vbox ), sub, FALSE, FALSE, 0 );

	cols = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 16 );
	gtk_box_set_homogeneous( GTK_BOX( cols ), TRUE );
	{
		GtkWidget *sw = gtk_scrolled_window_new();
		gtk_scrolled_window_set_policy( GTK_SCROLLED_WINDOW( sw ), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC );
		gtk_scrolled_window_set_min_content_height( GTK_SCROLLED_WINDOW( sw ), 160 );
		gtk_scrolled_window_set_child( GTK_SCROLLED_WINDOW( sw ), cols );
		gtk_widget_set_vexpand( sw, TRUE );
		gtk_box_pack_start( GTK_BOX( vbox ), sw, TRUE, TRUE, 0 );
	}
	for( cat = 0; cat < IMG_CAT_ALL; cat++ )
	{
		static const gchar *cls[3] = { "social", "academic", "personal" };
		GtkWidget *col = gtk_box_new( GTK_ORIENTATION_VERTICAL, 6 );
		GtkWidget *h = gtk_label_new( img_category_name( cat ) ), *hint = gtk_label_new( img_category_hint( cat ) );

		gtk_widget_add_css_class( col, "welcome-card" );
		gtk_widget_add_css_class( col, cls[cat] );
		gtk_widget_add_css_class( h, "welcome-cat" );
		gtk_label_set_xalign( GTK_LABEL( h ), 0 );
		gtk_label_set_xalign( GTK_LABEL( hint ), 0 );
		gtk_label_set_wrap( GTK_LABEL( hint ), TRUE );
		gtk_label_set_max_width_chars( GTK_LABEL( hint ), 30 );
		gtk_widget_add_css_class( hint, "dim" );
		gtk_widget_add_css_class( hint, "welcome-hint" );
		gtk_box_pack_start( GTK_BOX( col ), h, FALSE, FALSE, 0 );
		gtk_box_pack_start( GTK_BOX( col ), hint, FALSE, FALSE, 10 );
		{
			/* Three main choices up front; the rest behind "More formats" */
			GtkWidget *rev = gtk_revealer_new(), *more = gtk_box_new( GTK_ORIENTATION_VERTICAL, 0 ), *tog;
			gint       shown = 0, hidden = 0;

			for( i = 0; i < img_preset_count(); i++ )
			{
				GtkWidget *card;
				gboolean   big;

				if( ! ( img_preset_cats( i ) & ( 1 << cat ) ) )
					continue;
				card = make_card( &w, cat, i );
				big = g_strstr_len( img_preset_name( i ), -1, "4K" ) != NULL;
				if( shown < 3 && ! big )
				{
					gtk_box_pack_start( GTK_BOX( col ), card, FALSE, FALSE, 0 );
					shown++;
				}
				else
				{
					gtk_box_pack_start( GTK_BOX( more ), card, FALSE, FALSE, 0 );
					hidden++;
				}
			}
			gtk_revealer_set_child( GTK_REVEALER( rev ), more );
			gtk_revealer_set_transition_type( GTK_REVEALER( rev ), GTK_REVEALER_TRANSITION_TYPE_SLIDE_DOWN );
			if( hidden )
			{
				tog = gtk_button_new_with_label( _("More formats") );
				gtk_widget_add_css_class( tog, "welcome-more" );
				gtk_widget_set_halign( tog, GTK_ALIGN_START );
				g_object_set_data( G_OBJECT( tog ), "rev", rev );
				g_signal_connect( tog, "clicked", G_CALLBACK( more_clicked ), NULL );
				gtk_box_pack_start( GTK_BOX( col ), tog, FALSE, FALSE, 0 );
				gtk_box_pack_start( GTK_BOX( col ), rev, FALSE, FALSE, 0 );
			}
		}
		gtk_box_pack_start( GTK_BOX( cols ), col, TRUE, TRUE, 0 );
	}

	foot = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 10 );
	b = gtk_button_new_with_label( _("Open an existing project...") );
	gtk_widget_add_css_class( b, "welcome-link" );
	g_signal_connect( b, "clicked", G_CALLBACK( open_clicked ), &w );
	gtk_box_pack_start( GTK_BOX( foot ), b, FALSE, FALSE, 0 );
	b = gtk_button_new_with_label( _("Show every option") );
	gtk_widget_add_css_class( b, "welcome-link" );
	gtk_widget_set_tooltip_text( b, _("Start with Full HD and no filter on formats, templates or transitions") );
	g_signal_connect( b, "clicked", G_CALLBACK( everything_clicked ), &w );
	gtk_box_pack_start( GTK_BOX( foot ), b, FALSE, FALSE, 0 );
	check = gtk_check_button_new_with_label( _("Show this screen when Photeko starts") );
	gtk_check_button_set_active( GTK_CHECK_BUTTON( check ), TRUE );
	gtk_widget_set_hexpand( check, TRUE );
	gtk_widget_set_halign( check, GTK_ALIGN_END );
	gtk_box_pack_start( GTK_BOX( foot ), check, TRUE, TRUE, 0 );
	gtk_box_pack_start( GTK_BOX( vbox ), foot, FALSE, FALSE, 4 );

	response = gtk_dialog_run( GTK_DIALOG( dialog ) );
	welcome_set_enabled( gtk_check_button_get_active( GTK_CHECK_BUTTON( check ) ) );
	gtk_widget_destroy( dialog );

	if( response != GTK_RESPONSE_ACCEPT )
		return( IMG_WELCOME_QUIT );
	if( w.result == IMG_WELCOME_NEW )
	{
		img_category_set( w.cat );
		img_apply_preset( img, w.preset );
		img_transition_picker_refresh();
		img_template_ui_update( img );
	}
	return( w.result );
}
