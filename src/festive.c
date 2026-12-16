/*
 * Photeko - festive effects. See festive.h
 */
#include <math.h>
#include <glib/gi18n.h>
#include "festive.h"
#include "support.h"
#include "gtk4-compat.h"
#include "callbacks.h"

const gchar *
img_festive_name( gint kind )
{
	switch( kind )
	{
	case FESTIVE_SNOW:      return( _("Falling snow (Christmas)") );
	case FESTIVE_LIGHTS:    return( _("Twinkling lights (Christmas)") );
	case FESTIVE_CONFETTI:  return( _("Confetti (party, birthday)") );
	case FESTIVE_FIREWORKS: return( _("Fireworks (New Year)") );
	case FESTIVE_SPARKLES:  return( _("Golden sparkles") );
	case FESTIVE_BALLOONS:  return( _("Rising balloons (birthday)") );
	default:                return( _("None") );
	}
}

/* ---- helpers ------------------------------------------------------------ */

/* Deterministic pseudo random number in 0..1 from two integers */
static gdouble
rnd( gint a, gint b )
{
	guint x = (guint)a * 73856093u ^ (guint)b * 19349663u ^ 0x9e3779b9u;

	x ^= x >> 15; x *= 2246822519u; x ^= x >> 13; x *= 3266489917u; x ^= x >> 16;
	return( ( x & 0xffffff ) / 16777215.0 );
}

static const gdouble palette[8][3] = {
	{ 0.95, 0.20, 0.25 }, { 1.00, 0.78, 0.15 }, { 0.20, 0.75, 0.40 }, { 0.20, 0.55, 0.95 },
	{ 0.90, 0.35, 0.80 }, { 1.00, 0.55, 0.15 }, { 0.30, 0.90, 0.90 }, { 1.00, 1.00, 1.00 } };

static void
glow( cairo_t *cr, gdouble x, gdouble y, gdouble r, gdouble cr_, gdouble cg, gdouble cb, gdouble a )
{
	cairo_pattern_t *p = cairo_pattern_create_radial( x, y, 0, x, y, r );

	cairo_pattern_add_color_stop_rgba( p, 0.0, cr_, cg, cb, a );
	cairo_pattern_add_color_stop_rgba( p, 0.35, cr_, cg, cb, a * 0.45 );
	cairo_pattern_add_color_stop_rgba( p, 1.0, cr_, cg, cb, 0 );
	cairo_set_source( cr, p );
	cairo_arc( cr, x, y, r, 0, 2 * G_PI );
	cairo_fill( cr );
	cairo_pattern_destroy( p );
}

static void
star4( cairo_t *cr, gdouble x, gdouble y, gdouble r, gdouble a, gdouble cr_, gdouble cg, gdouble cb )
{
	gdouble w = r * 0.14;

	cairo_set_source_rgba( cr, cr_, cg, cb, a );
	cairo_move_to( cr, x, y - r );
	cairo_line_to( cr, x + w, y - w );
	cairo_line_to( cr, x + r, y );
	cairo_line_to( cr, x + w, y + w );
	cairo_line_to( cr, x, y + r );
	cairo_line_to( cr, x - w, y + w );
	cairo_line_to( cr, x - r, y );
	cairo_line_to( cr, x - w, y - w );
	cairo_close_path( cr );
	cairo_fill( cr );
}

/* ---- the effects -------------------------------------------------------- */

static void
fx_snow( cairo_t *cr, gdouble W, gdouble H, gdouble t, gint amount )
{
	gint    n = 30 + amount * 3, i;
	gdouble m = MIN( W, H );

	for( i = 0; i < n; i++ )
	{
		gdouble d = rnd( i, 1 );                       /* depth: 0 far, 1 near */
		gdouble sp = 0.05 + 0.10 * d;                  /* screen heights per second */
		gdouble r = m * ( 0.0028 + 0.0075 * d * d + 0.002 * rnd( i, 9 ) );
		gdouble y = fmod( rnd( i, 2 ) * 1.2 + sp * t, 1.2 ) - 0.1;
		gdouble x = rnd( i, 3 ) + sin( t * ( 0.5 + rnd( i, 4 ) ) + rnd( i, 5 ) * 6.28 ) * 0.02 * ( 0.4 + d );
		gdouble px = fmod( x + 1.0, 1.0 ) * W, py = y * H;

		if( r > m * 0.0075 && rnd( i, 6 ) > 0.55 )
		{
			/* a few near flakes are little crystals */
			gint k;

			cairo_save( cr );
			cairo_translate( cr, px, py );
			cairo_rotate( cr, t * 0.4 * ( rnd( i, 7 ) - 0.5 ) + rnd( i, 8 ) * 6.28 );
			cairo_set_source_rgba( cr, 1, 1, 1, 0.85 );
			cairo_set_line_width( cr, MAX( 1.0, r * 0.28 ) );
			cairo_set_line_cap( cr, CAIRO_LINE_CAP_ROUND );
			for( k = 0; k < 3; k++ )
			{
				cairo_save( cr );
				cairo_rotate( cr, k * G_PI / 3 );
				cairo_move_to( cr, -r * 1.7, 0 );
				cairo_line_to( cr, r * 1.7, 0 );
				cairo_stroke( cr );
				cairo_restore( cr );
			}
			cairo_restore( cr );
		}
		else
			glow( cr, px, py, r * 1.6, 1, 1, 1, 0.55 + 0.4 * d );
	}
}

static void
fx_lights( cairo_t *cr, gdouble W, gdouble H, gdouble t, gint amount )
{
	gdouble m = MIN( W, H );
	gint    swags = MAX( 2, (gint)( W / ( m * 0.55 ) + 0.5 ) ), per = 4 + amount / 20, s, b, idx = 0;
	gdouble sag = H * 0.055, sw = W / swags;

	cairo_set_operator( cr, CAIRO_OPERATOR_OVER );
	cairo_set_line_width( cr, MAX( 1.5, m * 0.004 ) );
	for( s = 0; s < swags; s++ )
	{
		gdouble x0 = s * sw, x1 = x0 + sw, y0 = -m * 0.01, cx = ( x0 + x1 ) / 2, cy = y0 + sag * 2;

		cairo_set_source_rgba( cr, 0.05, 0.18, 0.08, 0.95 );
		cairo_move_to( cr, x0, y0 );
		cairo_curve_to( cr, x0 + sw * 0.25, y0 + sag * 1.5, x1 - sw * 0.25, y0 + sag * 1.5, x1, y0 );
		cairo_stroke( cr );
		for( b = 0; b < per; b++, idx++ )
		{
			gdouble q = ( b + 0.5 ) / per, mq = 1 - q;
			gdouble bx = mq * mq * mq * x0 + 3 * mq * mq * q * ( x0 + sw * 0.25 ) +
						 3 * mq * q * q * ( x1 - sw * 0.25 ) + q * q * q * x1;
			gdouble by = mq * mq * mq * y0 + 3 * mq * mq * q * ( y0 + sag * 1.5 ) +
						 3 * mq * q * q * ( y0 + sag * 1.5 ) + q * q * q * y0 + m * 0.012;
			const gdouble *c = palette[idx % 4];
			gdouble tw = 0.55 + 0.45 * sin( t * ( 1.6 + 2.0 * rnd( idx, 1 ) ) + rnd( idx, 2 ) * 6.28 );
			gdouble r = m * 0.0105;

			(void)cx; (void)cy;
			cairo_set_operator( cr, CAIRO_OPERATOR_ADD );
			glow( cr, bx, by, m * 0.065, c[0], c[1], c[2], 0.55 * tw );
			cairo_set_operator( cr, CAIRO_OPERATOR_OVER );
			cairo_set_source_rgba( cr, 0.1, 0.1, 0.1, 0.9 );
			cairo_rectangle( cr, bx - r * 0.45, by - r * 1.5, r * 0.9, r * 0.9 );
			cairo_fill( cr );
			cairo_set_source_rgba( cr, c[0] * ( 0.55 + 0.45 * tw ), c[1] * ( 0.55 + 0.45 * tw ),
								   c[2] * ( 0.55 + 0.45 * tw ), 1 );
			cairo_save( cr );
			cairo_translate( cr, bx, by );
			cairo_scale( cr, 0.75, 1.15 );
			cairo_arc( cr, 0, 0, r, 0, 2 * G_PI );
			cairo_restore( cr );
			cairo_fill( cr );
			cairo_set_source_rgba( cr, 1, 1, 1, 0.55 * tw );
			cairo_arc( cr, bx - r * 0.25, by - r * 0.35, r * 0.28, 0, 2 * G_PI );
			cairo_fill( cr );
		}
	}
}

static void
fx_confetti( cairo_t *cr, gdouble W, gdouble H, gdouble t, gint amount )
{
	gint    n = 40 + amount * 2, i;
	gdouble m = MIN( W, H );

	for( i = 0; i < n; i++ )
	{
		gdouble delay = rnd( i, 1 ) * 1.4, sp = 0.16 + 0.22 * rnd( i, 2 );
		gdouble ph, x, y, ang, flip, sz;
		const gdouble *c = palette[(gint)( rnd( i, 3 ) * 7.99 )];

		if( t < delay )
			continue;
		ph = fmod( sp * ( t - delay ), 1.2 );
		y = ph - 0.08;
		x = rnd( i, 4 ) + 0.035 * sin( t * ( 1.0 + 1.5 * rnd( i, 5 ) ) + rnd( i, 6 ) * 6.28 );
		ang = t * ( 2 + 4 * rnd( i, 7 ) ) + rnd( i, 8 ) * 6.28;
		flip = cos( t * ( 3 + 5 * rnd( i, 9 ) ) + rnd( i, 10 ) * 6.28 );
		sz = m * ( 0.010 + 0.011 * rnd( i, 11 ) );
		cairo_save( cr );
		cairo_translate( cr, fmod( x + 1, 1 ) * W, y * H );
		cairo_rotate( cr, ang );
		cairo_scale( cr, 1, 0.15 + 0.85 * fabs( flip ) );
		cairo_set_source_rgba( cr, c[0], c[1], c[2], 0.95 );
		cairo_rectangle( cr, -sz, -sz * 0.55, sz * 2, sz * 1.1 );
		cairo_fill( cr );
		cairo_restore( cr );
	}
}

static void
fx_fireworks( cairo_t *cr, gdouble W, gdouble H, gdouble t, gint amount )
{
	gint k, K = 2 + amount / 30, j, M = 46;

	cairo_set_operator( cr, CAIRO_OPERATOR_ADD );
	for( k = 0; k < K; k++ )
	{
		gdouble P = 2.6 + 0.5 * rnd( k, 1 ), loc = t + rnd( k, 2 ) * P;
		gint    c = (gint)floor( loc / P );
		gdouble ph = loc - c * P, seed = k * 7 + c;
		gdouble bx = ( 0.15 + 0.7 * rnd( (gint)seed, 3 ) ) * W, by = ( 0.12 + 0.33 * rnd( (gint)seed, 4 ) ) * H;
		const gdouble *col = palette[(gint)( rnd( (gint)seed, 5 ) * 6.99 )];
		const gdouble *col2 = palette[(gint)( rnd( (gint)seed, 6 ) * 6.99 )];

		if( ph < 0.75 )
		{
			/* the rocket rising */
			gdouble q = ph / 0.75, e = 1 - pow( 1 - q, 2 );
			gdouble ry = H * 1.02 + ( by - H * 1.02 ) * e;

			cairo_set_source_rgba( cr, 1, 0.85, 0.5, 0.8 );
			cairo_set_line_width( cr, MAX( 1.5, H * 0.004 ) );
			cairo_move_to( cr, bx, ry + H * 0.05 );
			cairo_line_to( cr, bx, ry );
			cairo_stroke( cr );
			glow( cr, bx, ry, H * 0.02, 1, 0.9, 0.6, 0.8 );
		}
		else
		{
			gdouble te = ph - 0.75, life = 1.7;

			if( te > life )
				continue;
			if( te < 0.18 )
				glow( cr, bx, by, H * 0.22 * ( 1 - te / 0.18 ), 1, 1, 0.9, 0.55 * ( 1 - te / 0.18 ) );
			for( j = 0; j < M; j++ )
			{
				gdouble a = 2 * G_PI * j / M + rnd( (gint)seed, 20 + j ) * 0.15;
				gdouble v = H * ( 0.17 + 0.09 * rnd( (gint)seed, 70 + j ) );
				gdouble fade = pow( CLAMP( 1 - te / life, 0, 1 ), 1.4 ) * ( 0.75 + 0.25 * sin( te * 40 + j ) );
				gdouble d0 = ( 1 - exp( -2.6 * te ) ) / 2.6, d1 = ( 1 - exp( -2.6 * ( te - 0.06 ) ) ) / 2.6;
				gdouble g0 = H * 0.09 * te * te, g1 = H * 0.09 * ( te - 0.06 ) * ( te - 0.06 );
				gdouble x0 = bx + cos( a ) * v * d0, y0 = by + sin( a ) * v * d0 + g0;
				gdouble x1 = bx + cos( a ) * v * d1, y1 = by + sin( a ) * v * d1 + g1;
				const gdouble *cc = ( j % 3 == 0 ) ? col2 : col;

				if( te < 0.06 )
				{
					x1 = bx; y1 = by;
				}
				cairo_set_source_rgba( cr, cc[0], cc[1], cc[2], 0.9 * fade );
				cairo_set_line_width( cr, MAX( 1.2, H * 0.0035 ) );
				cairo_set_line_cap( cr, CAIRO_LINE_CAP_ROUND );
				cairo_move_to( cr, x1, y1 );
				cairo_line_to( cr, x0, y0 );
				cairo_stroke( cr );
				glow( cr, x0, y0, H * 0.012, cc[0], cc[1], cc[2], 0.6 * fade );
			}
		}
	}
	cairo_set_operator( cr, CAIRO_OPERATOR_OVER );
}

static void
fx_sparkles( cairo_t *cr, gdouble W, gdouble H, gdouble t, gint amount )
{
	gint    n = 14 + amount / 2, i;
	gdouble m = MIN( W, H );

	cairo_set_operator( cr, CAIRO_OPERATOR_ADD );
	for( i = 0; i < n; i++ )
	{
		gdouble per = 1.2 + 1.8 * rnd( i, 1 ), q = t / per + rnd( i, 2 );
		gint    cyc = (gint)floor( q );
		gdouble b = pow( MAX( 0, sin( 2 * G_PI * ( q - cyc ) * 0.5 ) ), 3 );
		gdouble x = rnd( i * 31 + cyc, 3 ) * W, y = rnd( i * 31 + cyc, 4 ) * H;
		gdouble r = m * ( 0.012 + 0.03 * rnd( i, 5 ) ) * b;

		if( b < 0.02 )
			continue;
		glow( cr, x, y, r * 1.6, 1, 0.85, 0.45, 0.45 * b );
		star4( cr, x, y, r, b, 1, 0.95, 0.75 );
	}
	cairo_set_operator( cr, CAIRO_OPERATOR_OVER );
}

static void
fx_balloons( cairo_t *cr, gdouble W, gdouble H, gdouble t, gint amount )
{
	gint    n = 5 + amount / 9, i;
	gdouble m = MIN( W, H );

	for( i = 0; i < n; i++ )
	{
		gdouble sp = 0.055 + 0.07 * rnd( i, 1 ), r = m * ( 0.035 + 0.03 * rnd( i, 2 ) );
		gdouble y = 1.25 - fmod( rnd( i, 3 ) * 1.4 + sp * t, 1.4 );
		gdouble x = ( 0.06 + 0.88 * rnd( i, 4 ) ) * W + sin( t * 0.9 + rnd( i, 5 ) * 6.28 ) * m * 0.02;
		gdouble py = y * H;
		const gdouble *c = palette[(gint)( rnd( i, 6 ) * 6.99 )];
		cairo_pattern_t *p;
		gdouble sway = sin( t * 1.3 + rnd( i, 7 ) * 6.28 ) * r * 0.35;

		/* string */
		cairo_set_source_rgba( cr, 1, 1, 1, 0.55 );
		cairo_set_line_width( cr, MAX( 1.0, m * 0.002 ) );
		cairo_move_to( cr, x, py + r * 1.25 );
		cairo_curve_to( cr, x + sway, py + r * 2.2, x - sway, py + r * 3.2, x + sway * 0.5, py + r * 4.4 );
		cairo_stroke( cr );
		/* knot */
		cairo_set_source_rgba( cr, c[0] * 0.8, c[1] * 0.8, c[2] * 0.8, 0.95 );
		cairo_move_to( cr, x, py + r * 1.18 );
		cairo_line_to( cr, x - r * 0.12, py + r * 1.38 );
		cairo_line_to( cr, x + r * 0.12, py + r * 1.38 );
		cairo_close_path( cr );
		cairo_fill( cr );
		/* body with a highlight */
		cairo_save( cr );
		cairo_translate( cr, x, py );
		cairo_scale( cr, 0.82, 1.0 );
		p = cairo_pattern_create_radial( -r * 0.35, -r * 0.4, r * 0.1, 0, 0, r * 1.2 );
		cairo_pattern_add_color_stop_rgba( p, 0, MIN( 1, c[0] + 0.45 ), MIN( 1, c[1] + 0.45 ), MIN( 1, c[2] + 0.45 ), 0.92 );
		cairo_pattern_add_color_stop_rgba( p, 0.55, c[0], c[1], c[2], 0.92 );
		cairo_pattern_add_color_stop_rgba( p, 1, c[0] * 0.55, c[1] * 0.55, c[2] * 0.55, 0.92 );
		cairo_set_source( cr, p );
		cairo_arc( cr, 0, 0, r, 0, 2 * G_PI );
		cairo_fill( cr );
		cairo_pattern_destroy( p );
		cairo_restore( cr );
	}
}

/* ---- entry point -------------------------------------------------------- */

void
img_festive_render( cairo_t *cr, gint w, gint h, const slide_struct *s, gdouble t, gdouble total )
{
	gdouble env = 1;
	gint    amount;

	if( ! s || s->fx_kind <= FESTIVE_NONE || s->fx_kind >= FESTIVE_COUNT || w < 16 || h < 16 )
		return;
	amount = CLAMP( s->fx_amount > 0 ? s->fx_amount : 50, 5, 100 );
	if( t < 0 )
		t = 2.2;                         /* editing: a still moment */
	else
	{
		/* fades in at the start and out at the end of the still part */
		env = CLAMP( t / 0.6, 0, 1 );
		if( total > 1.2 )
			env = MIN( env, CLAMP( ( total - t ) / 0.6, 0, 1 ) );
	}
	if( env <= 0.002 )
		return;
	cairo_save( cr );
	cairo_push_group( cr );
	switch( s->fx_kind )
	{
	case FESTIVE_SNOW:      fx_snow( cr, w, h, t, amount );      break;
	case FESTIVE_LIGHTS:    fx_lights( cr, w, h, t, amount );    break;
	case FESTIVE_CONFETTI:  fx_confetti( cr, w, h, t, amount );  break;
	case FESTIVE_FIREWORKS: fx_fireworks( cr, w, h, t, amount ); break;
	case FESTIVE_SPARKLES:  fx_sparkles( cr, w, h, t, amount );  break;
	case FESTIVE_BALLOONS:  fx_balloons( cr, w, h, t, amount );  break;
	default: break;
	}
	cairo_pop_group_to_source( cr );
	cairo_paint_with_alpha( cr, env );
	cairo_restore( cr );
}

/* ---- side panel --------------------------------------------------------- */

static GtkWidget *fx_combo, *fx_scale, *fx_box;
static gboolean   fx_updating = FALSE;

static void
fx_redraw( img_window_struct *img )
{
	img_taint_project( img );
	gtk_widget_queue_draw( img->image_area );
}

static void
fx_combo_changed( GtkComboBox *combo, img_window_struct *img )
{
	if( fx_updating || ! img->current_slide )
		return;
	img->current_slide->fx_kind = MAX( 0, gtk_combo_box_get_active( combo ) );
	gtk_widget_set_sensitive( fx_scale, img->current_slide->fx_kind > 0 );
	fx_redraw( img );
}

static void
fx_scale_changed( GtkRange *range, img_window_struct *img )
{
	if( fx_updating || ! img->current_slide )
		return;
	img->current_slide->fx_amount = (gint)gtk_range_get_value( range );
	fx_redraw( img );
}

GtkWidget *
img_festive_panel_new( img_window_struct *img )
{
	GtkWidget *l;
	gint       i;

	fx_box = gtk_box_new( GTK_ORIENTATION_VERTICAL, 6 );
	l = gtk_label_new( _("Drawn over the picture, under the text. It fades in and out with the slide.") );
	gtk_label_set_wrap( GTK_LABEL( l ), TRUE );
	gtk_label_set_xalign( GTK_LABEL( l ), 0 );
	gtk_widget_add_css_class( l, "dim-label" );
	gtk_box_append( GTK_BOX( fx_box ), l );

	fx_combo = gtk_combo_box_text_new();
	for( i = 0; i < FESTIVE_COUNT; i++ )
		gtk_combo_box_text_append_text( GTK_COMBO_BOX_TEXT( fx_combo ), img_festive_name( i ) );
	gtk_combo_box_set_active( GTK_COMBO_BOX( fx_combo ), 0 );
	g_signal_connect( fx_combo, "changed", G_CALLBACK( fx_combo_changed ), img );
	gtk_box_append( GTK_BOX( fx_box ), fx_combo );

	l = gtk_label_new( _("Amount:") );
	gtk_label_set_xalign( GTK_LABEL( l ), 0 );
	gtk_box_append( GTK_BOX( fx_box ), l );
	fx_scale = gtk_scale_new_with_range( GTK_ORIENTATION_HORIZONTAL, 5, 100, 5 );
	gtk_range_set_value( GTK_RANGE( fx_scale ), 50 );
	gtk_scale_set_draw_value( GTK_SCALE( fx_scale ), FALSE );
	gtk_widget_set_sensitive( fx_scale, FALSE );
	g_signal_connect( fx_scale, "value-changed", G_CALLBACK( fx_scale_changed ), img );
	gtk_box_append( GTK_BOX( fx_box ), fx_scale );
	return( fx_box );
}

void
img_festive_ui_update( img_window_struct *img )
{
	slide_struct *s = img->current_slide;

	if( ! fx_combo )
		return;
	fx_updating = TRUE;
	gtk_widget_set_sensitive( fx_box, s != NULL );
	gtk_combo_box_set_active( GTK_COMBO_BOX( fx_combo ), s ? CLAMP( s->fx_kind, 0, FESTIVE_COUNT - 1 ) : 0 );
	gtk_range_set_value( GTK_RANGE( fx_scale ), s && s->fx_amount > 0 ? s->fx_amount : 50 );
	gtk_widget_set_sensitive( fx_scale, s && s->fx_kind > 0 );
	fx_updating = FALSE;
}
