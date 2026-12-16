/*
 *  Copyright (c) 2009 Giuseppe Torelli <colossus73@gmail.com>
 * 
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License,or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU Library General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not,write to the Free Software
 *  Foundation,Inc.,59 Temple Place - Suite 330,Boston,MA 02111-1307,USA.
 */

/*
 * Modern transitions for Photeko: eased, cinematic effects commonly used in
 * social-network videos (smooth fade, dip to black/white, zoom, glide, whip
 * pan, spin and soft iris). All of them are drawn with cairo only.
 */

#include <cairo.h>
#include <glib.h>
#include <math.h>

/* Plug-in API */
void
img_get_plugin_info( gchar  **group,
					 gchar ***trans )
{
	gint i = 0;

	*group = "Modern";

	*trans = g_new( gchar *, 3 * 13 + 1 );
	(*trans)[i++] = "Smooth Fade";   (*trans)[i++] = "img_m_smooth_fade";  (*trans)[i++] = GINT_TO_POINTER( 100 );
	(*trans)[i++] = "Dip to Black";  (*trans)[i++] = "img_m_dip_black";    (*trans)[i++] = GINT_TO_POINTER( 101 );
	(*trans)[i++] = "Dip to White";  (*trans)[i++] = "img_m_dip_white";    (*trans)[i++] = GINT_TO_POINTER( 102 );
	(*trans)[i++] = "Zoom In";       (*trans)[i++] = "img_m_zoom_in";      (*trans)[i++] = GINT_TO_POINTER( 103 );
	(*trans)[i++] = "Zoom Out";      (*trans)[i++] = "img_m_zoom_out";     (*trans)[i++] = GINT_TO_POINTER( 104 );
	(*trans)[i++] = "Glide Left";    (*trans)[i++] = "img_m_glide_left";   (*trans)[i++] = GINT_TO_POINTER( 105 );
	(*trans)[i++] = "Glide Right";   (*trans)[i++] = "img_m_glide_right";  (*trans)[i++] = GINT_TO_POINTER( 106 );
	(*trans)[i++] = "Glide Up";      (*trans)[i++] = "img_m_glide_up";     (*trans)[i++] = GINT_TO_POINTER( 107 );
	(*trans)[i++] = "Glide Down";    (*trans)[i++] = "img_m_glide_down";   (*trans)[i++] = GINT_TO_POINTER( 108 );
	(*trans)[i++] = "Whip Pan";      (*trans)[i++] = "img_m_whip_pan";     (*trans)[i++] = GINT_TO_POINTER( 109 );
	(*trans)[i++] = "Spin Zoom";     (*trans)[i++] = "img_m_spin_zoom";    (*trans)[i++] = GINT_TO_POINTER( 110 );
	(*trans)[i++] = "Soft Iris";     (*trans)[i++] = "img_m_soft_iris";    (*trans)[i++] = GINT_TO_POINTER( 111 );
	(*trans)[i++] = "Cross Zoom";    (*trans)[i++] = "img_m_cross_zoom";   (*trans)[i++] = GINT_TO_POINTER( 112 );
	(*trans)[i++] = NULL;
}

/* ---- helpers ------------------------------------------------------------ */

/* Smooth start and stop (smootherstep) */
static gdouble
ease( gdouble t )
{
	t = CLAMP( t, 0.0, 1.0 );
	return( t * t * t * ( t * ( t * 6 - 15 ) + 10 ) );
}

static void
get_size( cairo_surface_t *s, gdouble *w, gdouble *h )
{
	*w = cairo_image_surface_get_width( s );
	*h = cairo_image_surface_get_height( s );
}

/* Paints @s scaled by @scale around the centre, rotated by @angle (radians),
 * moved by (dx, dy), with opacity @alpha. */
static void
paint_xf( cairo_t *cr, cairo_surface_t *s, gdouble scale, gdouble angle,
		  gdouble dx, gdouble dy, gdouble alpha )
{
	gdouble w, h;

	if( alpha <= 0.0 )
		return;
	get_size( s, &w, &h );
	cairo_save( cr );
	cairo_rectangle( cr, 0, 0, w, h );
	cairo_clip( cr );
	cairo_translate( cr, w / 2 + dx, h / 2 + dy );
	cairo_rotate( cr, angle );
	cairo_scale( cr, scale, scale );
	cairo_set_source_surface( cr, s, -w / 2, -h / 2 );
	cairo_paint_with_alpha( cr, CLAMP( alpha, 0.0, 1.0 ) );
	cairo_restore( cr );
}

static void
fill_color( cairo_t *cr, cairo_surface_t *ref, gdouble v )
{
	gdouble w, h;
	get_size( ref, &w, &h );
	cairo_set_source_rgb( cr, v, v, v );
	cairo_rectangle( cr, 0, 0, w, h );
	cairo_fill( cr );
}

/* ---- transitions -------------------------------------------------------- */

void img_m_smooth_fade( cairo_t *cr, cairo_surface_t *from, cairo_surface_t *to, gdouble p )
{
	gdouble e = ease( p );
	paint_xf( cr, from, 1, 0, 0, 0, 1 );
	paint_xf( cr, to,   1, 0, 0, 0, e );
}

static void
dip( cairo_t *cr, cairo_surface_t *from, cairo_surface_t *to, gdouble p, gdouble v )
{
	fill_color( cr, from, v );
	if( p < 0.5 )
		paint_xf( cr, from, 1, 0, 0, 0, 1.0 - ease( p * 2 ) );
	else
		paint_xf( cr, to,   1, 0, 0, 0, ease( ( p - 0.5 ) * 2 ) );
}

void img_m_dip_black( cairo_t *cr, cairo_surface_t *from, cairo_surface_t *to, gdouble p )
{ dip( cr, from, to, p, 0.0 ); }

void img_m_dip_white( cairo_t *cr, cairo_surface_t *from, cairo_surface_t *to, gdouble p )
{ dip( cr, from, to, p, 1.0 ); }

void img_m_zoom_in( cairo_t *cr, cairo_surface_t *from, cairo_surface_t *to, gdouble p )
{
	gdouble e = ease( p );
	paint_xf( cr, to,   0.75 + 0.25 * e, 0, 0, 0, 1 );
	paint_xf( cr, from, 1.0 + 0.6 * e,   0, 0, 0, 1.0 - e );
}

void img_m_zoom_out( cairo_t *cr, cairo_surface_t *from, cairo_surface_t *to, gdouble p )
{
	gdouble e = ease( p );
	paint_xf( cr, to,   1.6 - 0.6 * e, 0, 0, 0, 1 );
	paint_xf( cr, from, 1.0 - 0.3 * e, 0, 0, 0, 1.0 - e );
}

void img_m_cross_zoom( cairo_t *cr, cairo_surface_t *from, cairo_surface_t *to, gdouble p )
{
	gdouble e = ease( p );
	paint_xf( cr, from, 1.0 + 0.12 * e,         0, 0, 0, 1 );
	paint_xf( cr, to,   1.12 - 0.12 * e,        0, 0, 0, e );
}

/* Eased push: the outgoing picture moves only half way (parallax) and dims */
static void
glide( cairo_t *cr, cairo_surface_t *from, cairo_surface_t *to, gdouble p,
	   gdouble dirx, gdouble diry )
{
	gdouble w, h, e = ease( p );

	get_size( from, &w, &h );
	paint_xf( cr, from, 1, 0, -dirx * w * 0.35 * e, -diry * h * 0.35 * e, 1 );
	cairo_set_source_rgba( cr, 0, 0, 0, 0.45 * e );
	cairo_paint( cr );
	paint_xf( cr, to, 1, 0, dirx * w * ( 1.0 - e ), diry * h * ( 1.0 - e ), 1 );
}

void img_m_glide_left( cairo_t *cr, cairo_surface_t *f, cairo_surface_t *t, gdouble p )
{ glide( cr, f, t, p, 1, 0 ); }
void img_m_glide_right( cairo_t *cr, cairo_surface_t *f, cairo_surface_t *t, gdouble p )
{ glide( cr, f, t, p, -1, 0 ); }
void img_m_glide_up( cairo_t *cr, cairo_surface_t *f, cairo_surface_t *t, gdouble p )
{ glide( cr, f, t, p, 0, 1 ); }
void img_m_glide_down( cairo_t *cr, cairo_surface_t *f, cairo_surface_t *t, gdouble p )
{ glide( cr, f, t, p, 0, -1 ); }

/* Fast horizontal pan with a motion trail */
void img_m_whip_pan( cairo_t *cr, cairo_surface_t *from, cairo_surface_t *to, gdouble p )
{
	gdouble w, h, e = ease( p );
	gint    k;
	gdouble speed = sin( p * G_PI );   /* trail length follows the speed */

	get_size( from, &w, &h );
	fill_color( cr, from, 0 );
	for( k = 6; k >= 0; k-- )
	{
		gdouble ee = ease( p - k * 0.018 * speed );
		gdouble a = ( k == 0 ) ? 1.0 : 0.22;
		paint_xf( cr, from, 1, 0, -w * ee, 0, a );
		paint_xf( cr, to,   1, 0,  w * ( 1.0 - ee ), 0, a );
	}
	(void)e;
}

void img_m_spin_zoom( cairo_t *cr, cairo_surface_t *from, cairo_surface_t *to, gdouble p )
{
	gdouble e = ease( p );
	paint_xf( cr, from, 1.0 + 0.5 * e, e * 0.35, 0, 0, 1.0 - e );
	paint_xf( cr, to,   0.55 + 0.45 * e, -( 1.0 - e ) * 0.35, 0, 0, e );
}

/* Circular reveal with a soft edge */
void img_m_soft_iris( cairo_t *cr, cairo_surface_t *from, cairo_surface_t *to, gdouble p )
{
	gdouble          w, h, diag, r, soft;
	cairo_pattern_t *pat;
	gdouble          e = ease( p );

	get_size( from, &w, &h );
	diag = sqrt( w * w + h * h ) / 2;
	soft = diag * 0.25;
	r = e * ( diag + soft );

	paint_xf( cr, from, 1, 0, 0, 0, 1 );

	pat = cairo_pattern_create_radial( w / 2, h / 2, MAX( 0, r - soft ),
									   w / 2, h / 2, r + 0.001 );
	cairo_pattern_add_color_stop_rgba( pat, 0, 0, 0, 0, 1 );
	cairo_pattern_add_color_stop_rgba( pat, 1, 0, 0, 0, 0 );
	cairo_set_source_surface( cr, to, 0, 0 );
	cairo_mask( cr, pat );
	cairo_pattern_destroy( pat );
}
