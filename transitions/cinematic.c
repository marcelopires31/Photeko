/*
 * Cinematic transitions for Photeko: blur dissolve, light leak, zoom through,
 * glitch, parallax slide, page curl and slice reveal. All of them are drawn
 * with cairo only and are eased, like the "Modern" family.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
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

	*group = "Cinematic";

	*trans = g_new( gchar *, 3 * 14 + 1 );
	(*trans)[i++] = "Blur Dissolve";   (*trans)[i++] = "img_c_blur_dissolve";  (*trans)[i++] = GINT_TO_POINTER( 113 );
	(*trans)[i++] = "Light Leak";      (*trans)[i++] = "img_c_light_leak";     (*trans)[i++] = GINT_TO_POINTER( 114 );
	(*trans)[i++] = "Zoom Through";    (*trans)[i++] = "img_c_zoom_through";   (*trans)[i++] = GINT_TO_POINTER( 115 );
	(*trans)[i++] = "Glitch";          (*trans)[i++] = "img_c_glitch";         (*trans)[i++] = GINT_TO_POINTER( 116 );
	(*trans)[i++] = "Parallax Slide";  (*trans)[i++] = "img_c_parallax";       (*trans)[i++] = GINT_TO_POINTER( 117 );
	(*trans)[i++] = "Page Curl";       (*trans)[i++] = "img_c_page_curl";      (*trans)[i++] = GINT_TO_POINTER( 118 );
	(*trans)[i++] = "Slice Reveal";    (*trans)[i++] = "img_c_slice_reveal";   (*trans)[i++] = GINT_TO_POINTER( 119 );
	(*trans)[i++] = "Golden Flare";    (*trans)[i++] = "img_c_golden_flare";   (*trans)[i++] = GINT_TO_POINTER( 120 );
	(*trans)[i++] = "Film Burn";       (*trans)[i++] = "img_c_film_burn";      (*trans)[i++] = GINT_TO_POINTER( 121 );
	(*trans)[i++] = "Camera Flash";    (*trans)[i++] = "img_c_flash";          (*trans)[i++] = GINT_TO_POINTER( 122 );
	(*trans)[i++] = "Bokeh Lights";    (*trans)[i++] = "img_c_bokeh";          (*trans)[i++] = GINT_TO_POINTER( 123 );
	(*trans)[i++] = "Light Sweep";     (*trans)[i++] = "img_c_light_sweep";    (*trans)[i++] = GINT_TO_POINTER( 124 );
	(*trans)[i++] = "Prism Split";     (*trans)[i++] = "img_c_prism";          (*trans)[i++] = GINT_TO_POINTER( 125 );
	(*trans)[i++] = "Dip to Black";    (*trans)[i++] = "img_c_dip_black";      (*trans)[i++] = GINT_TO_POINTER( 126 );
	(*trans)[i++] = NULL;
}

/* ---- helpers ------------------------------------------------------------ */

static gdouble
ease( gdouble t )
{
	t = CLAMP( t, 0.0, 1.0 );
	return( t * t * t * ( t * ( t * 6 - 15 ) + 10 ) );
}

/* 0 before @a, 1 after @b, smooth in between */
static gdouble
window( gdouble t, gdouble a, gdouble b )
{
	return( ease( ( t - a ) / ( b - a ) ) );
}

static void
get_size( cairo_surface_t *s, gdouble *w, gdouble *h )
{
	*w = cairo_image_surface_get_width( s );
	*h = cairo_image_surface_get_height( s );
}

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

/* Like paint_xf but blurred. The blur is made by shrinking the picture and
 * stretching it back with a smooth filter; @blur goes from 0 (sharp) to 1. */
static void
paint_blur( cairo_t *cr, cairo_surface_t *s, gdouble blur, gdouble scale,
			gdouble alpha )
{
	gdouble          w, h, k;
	gint             sw, sh;
	cairo_surface_t *small;
	cairo_t         *c2;

	if( alpha <= 0.0 )
		return;
	if( blur < 0.02 )
	{
		paint_xf( cr, s, scale, 0, 0, 0, alpha );
		return;
	}
	get_size( s, &w, &h );
	k = 1.0 + blur * 22.0;
	sw = MAX( 2, (gint)( w / k ) );
	sh = MAX( 2, (gint)( h / k ) );
	small = cairo_image_surface_create( CAIRO_FORMAT_ARGB32, sw, sh );
	c2 = cairo_create( small );
	cairo_scale( c2, sw / w, sh / h );
	cairo_set_source_surface( c2, s, 0, 0 );
	cairo_pattern_set_filter( cairo_get_source( c2 ), CAIRO_FILTER_BEST );
	cairo_paint( c2 );
	cairo_destroy( c2 );

	cairo_save( cr );
	cairo_rectangle( cr, 0, 0, w, h );
	cairo_clip( cr );
	cairo_translate( cr, w / 2, h / 2 );
	cairo_scale( cr, scale * w / sw, scale * h / sh );
	cairo_set_source_surface( cr, small, -sw / 2.0, -sh / 2.0 );
	cairo_pattern_set_filter( cairo_get_source( cr ), CAIRO_FILTER_BILINEAR );
	cairo_pattern_set_extend( cairo_get_source( cr ), CAIRO_EXTEND_PAD );
	cairo_paint_with_alpha( cr, CLAMP( alpha, 0.0, 1.0 ) );
	cairo_restore( cr );
	cairo_surface_destroy( small );
}

/* ---- transitions -------------------------------------------------------- */

/* Both pictures defocus into each other */
void img_c_blur_dissolve( cairo_t *cr, cairo_surface_t *from, cairo_surface_t *to, gdouble p )
{
	gdouble e = ease( p );
	gdouble b = sin( e * G_PI );                 /* blur is strongest in the middle */

	paint_blur( cr, from, b * 0.9 + e * 0.1, 1.0 + 0.05 * e, 1 );
	paint_blur( cr, to,   b * 0.9 + ( 1 - e ) * 0.1, 1.05 - 0.05 * e, e );
}

/* A warm flare washes over the picture and reveals the next one */
void img_c_light_leak( cairo_t *cr, cairo_surface_t *from, cairo_surface_t *to, gdouble p )
{
	gdouble          w, h, e = ease( p ), g = pow( sin( p * G_PI ), 1.4 );
	cairo_pattern_t *pat;
	gdouble          cx, cy, r;

	get_size( from, &w, &h );
	paint_xf( cr, from, 1.0 + 0.03 * e, 0, 0, 0, 1 );
	paint_xf( cr, to,   1.03 - 0.03 * e, 0, 0, 0, window( p, 0.3, 0.7 ) );

	cairo_set_operator( cr, CAIRO_OPERATOR_SCREEN );
	/* a big soft flare that travels from the right corner to the left */
	cx = w * ( 1.15 - 1.3 * e );
	cy = h * ( 0.15 + 0.2 * e );
	r = MAX( w, h ) * 0.95;
	pat = cairo_pattern_create_radial( cx, cy, 0, cx, cy, r );
	cairo_pattern_add_color_stop_rgba( pat, 0.0, 1.0, 0.88, 0.55, 0.95 * g );
	cairo_pattern_add_color_stop_rgba( pat, 0.35, 1.0, 0.50, 0.22, 0.70 * g );
	cairo_pattern_add_color_stop_rgba( pat, 0.7, 0.9, 0.18, 0.35, 0.30 * g );
	cairo_pattern_add_color_stop_rgba( pat, 1.0, 0.7, 0.1, 0.4, 0.0 );
	cairo_set_source( cr, pat );
	cairo_rectangle( cr, 0, 0, w, h );
	cairo_fill( cr );
	cairo_pattern_destroy( pat );
	/* a second, smaller flare */
	cx = w * ( 0.2 + 0.5 * e );
	cy = h * 0.95;
	pat = cairo_pattern_create_radial( cx, cy, 0, cx, cy, r * 0.6 );
	cairo_pattern_add_color_stop_rgba( pat, 0.0, 1.0, 0.7, 0.4, 0.55 * g );
	cairo_pattern_add_color_stop_rgba( pat, 1.0, 1.0, 0.4, 0.2, 0.0 );
	cairo_set_source( cr, pat );
	cairo_rectangle( cr, 0, 0, w, h );
	cairo_fill( cr );
	cairo_pattern_destroy( pat );
	/* overall warm wash at the peak */
	cairo_set_source_rgba( cr, 1.0, 0.8, 0.55, 0.28 * g );
	cairo_paint( cr );
	cairo_set_operator( cr, CAIRO_OPERATOR_OVER );
}

/* Dive into the picture and come out of the next one (with a speed trail) */
void img_c_zoom_through( cairo_t *cr, cairo_surface_t *from, cairo_surface_t *to, gdouble p )
{
	gint    k;
	gdouble w, h, speed = sin( p * G_PI );
	gdouble a_out = 1.0 - window( p, 0.30, 0.70 );
	gdouble a_in  = window( p, 0.25, 0.65 );

	get_size( from, &w, &h );
	cairo_set_source_rgb( cr, 0, 0, 0 );
	cairo_paint( cr );
	for( k = 7; k >= 0; k-- )
	{
		gdouble pk = p - k * 0.012 * speed;
		gdouble z_out = 1.0 + 1.6 * ease( pk );
		gdouble z_in  = 1.9 - 0.9 * ease( pk );
		gdouble a = ( k == 0 ) ? 1.0 : 0.16;

		paint_xf( cr, from, z_out, 0, 0, 0, a * a_out );
		paint_xf( cr, to,   z_in,  0, 0, 0, a * a_in );
	}
}

/* ---- glitch ---- */

static gdouble
rnd( gint a, gint b )
{
	guint x = (guint)a * 73856093u ^ (guint)b * 19349663u;
	x ^= x >> 13; x *= 1274126177u; x ^= x >> 16;
	return( ( x & 0xffff ) / 65535.0 );
}

/* Paints @s inside the current clip with the red/green/blue channels
 * shifted horizontally by @d pixels. */
static void
paint_rgb_split( cairo_t *cr, cairo_surface_t *s, gdouble d )
{
	static const gdouble col[3][3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
	gint c;

	cairo_save( cr );
	cairo_set_operator( cr, CAIRO_OPERATOR_ADD );
	for( c = 0; c < 3; c++ )
	{
		gdouble dx = ( c - 1 ) * d;

		cairo_push_group( cr );
		cairo_set_source_surface( cr, s, dx, 0 );
		cairo_pattern_set_extend( cairo_get_source( cr ), CAIRO_EXTEND_PAD );
		cairo_paint( cr );
		cairo_set_operator( cr, CAIRO_OPERATOR_MULTIPLY );
		cairo_set_source_rgb( cr, col[c][0], col[c][1], col[c][2] );
		cairo_paint( cr );
		cairo_pop_group_to_source( cr );
		cairo_paint( cr );
	}
	cairo_restore( cr );
}

void img_c_glitch( cairo_t *cr, cairo_surface_t *from, cairo_surface_t *to, gdouble p )
{
	gdouble w, h, power = pow( sin( p * G_PI ), 0.7 );
	gint    n = 14, i, tick = (gint)( p * 22 );

	get_size( from, &w, &h );
	cairo_set_source_rgb( cr, 0, 0, 0 );
	cairo_paint( cr );
	for( i = 0; i < n; i++ )
	{
		gdouble y0 = floor( h * i / n ), y1 = ( i == n - 1 ) ? h : floor( h * ( i + 1 ) / n );
		/* every band flips to the next picture at its own moment */
		gdouble sw_t = 0.30 + 0.40 * rnd( i, 7 );
		cairo_surface_t *src = p < sw_t ? from : to;
		gdouble shift = 0;
		gdouble rs = power * w * 0.012;

		if( rnd( i, tick ) > 0.55 )
			shift = ( rnd( i, tick + 99 ) - 0.5 ) * w * 0.14 * power;
		if( rnd( i, tick + 31 ) > 0.7 )
			rs *= 3.0;
		cairo_save( cr );
		cairo_rectangle( cr, 0, y0, w, y1 - y0 );
		cairo_clip( cr );
		cairo_translate( cr, shift, 0 );
		paint_rgb_split( cr, src, rs );
		cairo_restore( cr );
	}
}

/* The new picture slides over the old one, which moves less and shrinks, with a soft shadow */
void img_c_parallax( cairo_t *cr, cairo_surface_t *from, cairo_surface_t *to, gdouble p )
{
	gdouble          w, h, e = ease( p ), x;
	cairo_pattern_t *pat;

	get_size( from, &w, &h );
	cairo_set_source_rgb( cr, 0, 0, 0 );
	cairo_paint( cr );
	paint_xf( cr, from, 1.0 - 0.07 * e, 0, -w * 0.22 * e, 0, 1.0 - 0.55 * e );
	x = w * ( 1.0 - e );
	/* shadow cast by the new picture */
	pat = cairo_pattern_create_linear( x - w * 0.12, 0, x, 0 );
	cairo_pattern_add_color_stop_rgba( pat, 0, 0, 0, 0, 0 );
	cairo_pattern_add_color_stop_rgba( pat, 1, 0, 0, 0, 0.5 * sin( p * G_PI * 0.5 + 0.3 ) );
	cairo_set_source( cr, pat );
	cairo_rectangle( cr, x - w * 0.12, 0, w * 0.12, h );
	cairo_fill( cr );
	cairo_pattern_destroy( pat );
	paint_xf( cr, to, 1.0 + 0.04 * ( 1.0 - e ), 0, x, 0, 1 );
}

/* Clips to the half plane on one side of the line n.x = sf (side -1: the side
 * where n.x < sf, +1 the other one). */
static void
clip_half_plane( cairo_t *cr, gdouble nx, gdouble ny, gdouble sf, gint side )
{
	gdouble px = nx * sf, py = ny * sf;
	gdouble dx = -ny, dy = nx, B = 20000;
	gdouble ox = nx * side * B, oy = ny * side * B;

	cairo_move_to( cr, px - dx * B, py - dy * B );
	cairo_line_to( cr, px + dx * B, py + dy * B );
	cairo_line_to( cr, px + dx * B + ox, py + dy * B + oy );
	cairo_line_to( cr, px - dx * B + ox, py - dy * B + oy );
	cairo_close_path( cr );
	cairo_clip( cr );
}

/* The old page folds over from the right, like turning a page */
void img_c_page_curl( cairo_t *cr, cairo_surface_t *from, cairo_surface_t *to, gdouble p )
{
	gdouble          w, h, e = ease( p );
	gdouble          th = 0.22;                       /* tilt of the fold line */
	gdouble          nx = cos( th ), ny = sin( th );
	gdouble          smax, sf;
	cairo_matrix_t   m;
	cairo_pattern_t *pat;

	get_size( from, &w, &h );
	smax = w * nx + h * ny;
	sf = smax * ( 1.0 - e );

	/* the next picture underneath */
	paint_xf( cr, to, 1, 0, 0, 0, 1 );

	/* shadow the fold throws on it */
	cairo_save( cr );
	clip_half_plane( cr, nx, ny, sf, +1 );
	pat = cairo_pattern_create_linear( nx * sf, ny * sf, nx * ( sf + w * 0.14 ), ny * ( sf + w * 0.14 ) );
	cairo_pattern_add_color_stop_rgba( pat, 0, 0, 0, 0, 0.45 * sin( p * G_PI * 0.5 + 0.2 ) );
	cairo_pattern_add_color_stop_rgba( pat, 1, 0, 0, 0, 0 );
	cairo_set_source( cr, pat );
	cairo_rectangle( cr, 0, 0, w, h );
	cairo_fill( cr );
	cairo_pattern_destroy( pat );
	cairo_restore( cr );

	/* the part of the old page still lying flat */
	cairo_save( cr );
	clip_half_plane( cr, nx, ny, sf, -1 );
	cairo_rectangle( cr, 0, 0, w, h );
	cairo_clip( cr );
	cairo_set_source_surface( cr, from, 0, 0 );
	cairo_paint( cr );
	cairo_restore( cr );

	/* the folded flap: the page mirrored on the fold, back of the paper, shaded like a cylinder */
	if( sf > 0.5 && sf < smax - 0.5 )
	{
		cairo_save( cr );
		clip_half_plane( cr, nx, ny, sf, -1 );
		cairo_rectangle( cr, 0, 0, w, h );
		cairo_clip( cr );
		cairo_push_group( cr );
		cairo_matrix_init( &m, 1 - 2 * nx * nx, -2 * nx * ny, -2 * nx * ny, 1 - 2 * ny * ny,
						   2 * sf * nx, 2 * sf * ny );
		cairo_save( cr );
		cairo_transform( cr, &m );
		cairo_set_source_surface( cr, from, 0, 0 );
		cairo_paint( cr );
		cairo_restore( cr );
		cairo_set_operator( cr, CAIRO_OPERATOR_ATOP );
		pat = cairo_pattern_create_linear( nx * sf, ny * sf, nx * ( sf - w * 0.30 ), ny * ( sf - w * 0.30 ) );
		cairo_pattern_add_color_stop_rgba( pat, 0.00, 0, 0, 0, 0.42 );
		cairo_pattern_add_color_stop_rgba( pat, 0.10, 1, 1, 1, 0.32 );
		cairo_pattern_add_color_stop_rgba( pat, 0.45, 0.9, 0.9, 0.9, 0.12 );
		cairo_pattern_add_color_stop_rgba( pat, 1.00, 0, 0, 0, 0.18 );
		cairo_set_source( cr, pat );
		cairo_paint( cr );
		cairo_pattern_destroy( pat );
		cairo_pop_group_to_source( cr );
		cairo_paint( cr );
		cairo_restore( cr );
	}
}

/* Vertical strips go up one after the other, each one taking the next picture with it */
void img_c_slice_reveal( cairo_t *cr, cairo_surface_t *from, cairo_surface_t *to, gdouble p )
{
	gdouble w, h;
	gint    n = 10, i;

	get_size( from, &w, &h );
	for( i = 0; i < n; i++ )
	{
		gdouble d = 0.45 * i / ( n - 1 );
		gdouble e = ease( ( p - d ) / 0.55 );

		cairo_save( cr );
		cairo_rectangle( cr, w * i / n, 0, w / n + 1, h );
		cairo_clip( cr );
		paint_xf( cr, from, 1, 0, 0, -h * e, 1 );
		paint_xf( cr, to,   1, 0, 0,  h * ( 1.0 - e ), 1 );
		cairo_restore( cr );
	}
}

/* ---- more light effects ----------------------------------------------------- */

/* soft radial glow of colour (r,g,b) at (cx,cy), radius @rad, strength @a */
static void
glow( cairo_t *cr, gdouble w, gdouble h, gdouble cx, gdouble cy, gdouble rad,
	  gdouble r, gdouble g, gdouble b, gdouble a )
{
	cairo_pattern_t *pat;

	if( a <= 0.001 )
		return;
	pat = cairo_pattern_create_radial( cx, cy, 0, cx, cy, rad );
	cairo_pattern_add_color_stop_rgba( pat, 0.0, r, g, b, a );
	cairo_pattern_add_color_stop_rgba( pat, 0.4, r, g, b, a * 0.45 );
	cairo_pattern_add_color_stop_rgba( pat, 1.0, r, g, b, 0 );
	cairo_set_source( cr, pat );
	{
		/* only the square around the light: the rest would be transparent */
		gdouble x0 = MAX( 0, cx - rad ), y0 = MAX( 0, cy - rad ), x1 = MIN( w, cx + rad ), y1 = MIN( h, cy + rad );
		if( x1 > x0 && y1 > y0 )
		{
			cairo_rectangle( cr, floor( x0 ), floor( y0 ), ceil( x1 - x0 ) + 1, ceil( y1 - y0 ) + 1 );
			cairo_fill( cr );
		}
		else
			cairo_new_path( cr );
	}
	cairo_pattern_destroy( pat );
}

/* Anamorphic lens flare: a long golden streak crosses the frame with a few
 * light rings, and the next picture appears behind it */
void img_c_golden_flare( cairo_t *cr, cairo_surface_t *from, cairo_surface_t *to, gdouble p )
{
	gdouble          w, h, e = ease( p ), g = pow( sin( p * G_PI ), 1.2 ), cx, cy, k;
	cairo_pattern_t *pat;
	gint             i;

	get_size( from, &w, &h );
	paint_xf( cr, from, 1.0 + 0.02 * e, 0, 0, 0, 1 );
	paint_xf( cr, to,   1.02 - 0.02 * e, 0, 0, 0, window( p, 0.35, 0.7 ) );
	cx = w * ( -0.1 + 1.2 * e );
	cy = h * 0.42;
	cairo_set_operator( cr, CAIRO_OPERATOR_SCREEN );
	/* horizontal streak */
	pat = cairo_pattern_create_linear( 0, cy - h * 0.06, 0, cy + h * 0.06 );
	cairo_pattern_add_color_stop_rgba( pat, 0.0, 1.0, 0.75, 0.3, 0 );
	cairo_pattern_add_color_stop_rgba( pat, 0.5, 1.0, 0.85, 0.55, 0.85 * g );
	cairo_pattern_add_color_stop_rgba( pat, 1.0, 1.0, 0.75, 0.3, 0 );
	cairo_set_source( cr, pat );
	cairo_rectangle( cr, 0, cy - h * 0.06, w, h * 0.12 );
	cairo_fill( cr );
	cairo_pattern_destroy( pat );
	glow( cr, w, h, cx, cy, MAX( w, h ) * 0.55, 1.0, 0.82, 0.45, 0.95 * g );
	glow( cr, w, h, cx, cy, MAX( w, h ) * 0.12, 1.0, 1.0, 0.92, g );
	/* rings along the line from the flare through the centre */
	for( i = 1; i <= 3; i++ )
	{
		k = 0.35 * i;
		glow( cr, w, h, cx + ( w / 2 - cx ) * k * 2, cy + ( h / 2 - cy ) * k * 2,
			  MIN( w, h ) * ( 0.05 + 0.03 * i ), 0.6 + 0.1 * i, 0.7, 1.0 - 0.15 * i, 0.35 * g );
	}
	cairo_set_source_rgba( cr, 1.0, 0.85, 0.6, 0.22 * g );
	cairo_paint( cr );
	cairo_set_operator( cr, CAIRO_OPERATOR_OVER );
}

/* Old film burning: a hot orange hole grows from a corner, flickers and opens
 * on the next picture */
void img_c_film_burn( cairo_t *cr, cairo_surface_t *from, cairo_surface_t *to, gdouble p )
{
	gdouble          w, h, e = ease( p ), g = sin( p * G_PI ), rad, fl;
	cairo_pattern_t *pat;

	get_size( from, &w, &h );
	fl = 0.85 + 0.15 * sin( p * 57.0 ) * sin( p * 23.0 );   /* flicker */
	paint_xf( cr, from, 1, 0, 0, 0, 1 );
	/* the next picture shows through the burnt hole */
	rad = hypot( w, h ) * 1.15 * window( p, 0.15, 0.85 );
	cairo_save( cr );
	cairo_arc( cr, w * 0.85, h * 0.8, MAX( 0.1, rad ), 0, 2 * G_PI );
	cairo_clip( cr );
	paint_xf( cr, to, 1.0, 0, 0, 0, 1 );
	cairo_restore( cr );
	/* burning edge */
	cairo_set_operator( cr, CAIRO_OPERATOR_SCREEN );
	pat = cairo_pattern_create_radial( w * 0.85, h * 0.8, MAX( 0.1, rad * 0.75 ), w * 0.85, h * 0.8, rad * 1.1 + 1 );
	cairo_pattern_add_color_stop_rgba( pat, 0.0, 1.0, 0.45, 0.05, 0 );
	cairo_pattern_add_color_stop_rgba( pat, 0.55, 1.0, 0.62, 0.15, 0.9 * fl * g + 0.1 );
	cairo_pattern_add_color_stop_rgba( pat, 0.8, 1.0, 0.95, 0.7, 0.8 * fl * g );
	cairo_pattern_add_color_stop_rgba( pat, 1.0, 0.8, 0.15, 0.0, 0 );
	cairo_set_source( cr, pat );
	cairo_rectangle( cr, 0, 0, w, h );
	cairo_fill( cr );
	cairo_pattern_destroy( pat );
	glow( cr, w, h, w * 0.1, h * 0.1, MAX( w, h ) * 0.7, 1.0, 0.4, 0.1, 0.35 * g * fl );
	cairo_set_operator( cr, CAIRO_OPERATOR_OVER );
	(void)e;
}

/* Camera flash: the picture blows out to white and the next one settles in */
void img_c_flash( cairo_t *cr, cairo_surface_t *from, cairo_surface_t *to, gdouble p )
{
	gdouble w, h, f;

	get_size( from, &w, &h );
	if( p < 0.45 )
		paint_xf( cr, from, 1.0 + 0.04 * ease( p / 0.45 ), 0, 0, 0, 1 );
	else
		paint_xf( cr, to, 1.04 - 0.04 * ease( ( p - 0.45 ) / 0.55 ), 0, 0, 0, 1 );
	/* sharp rise, slower fall, like a real flash */
	f = p < 0.45 ? pow( p / 0.45, 3 ) : pow( 1.0 - ( p - 0.45 ) / 0.55, 1.6 );
	cairo_set_source_rgba( cr, 1, 1, 0.97, CLAMP( f, 0, 1 ) );
	cairo_paint( cr );
}

/* Out-of-focus lights drift across while the pictures dissolve */
void img_c_bokeh( cairo_t *cr, cairo_surface_t *from, cairo_surface_t *to, gdouble p )
{
	gdouble w, h, e = ease( p ), g = sin( p * G_PI );
	gint    i;
	static const gdouble spot[14][5] = {   /* x, y, size, hue (0 warm .. 1 cold), speed */
		{ 0.10, 0.20, 0.10, 0.1, 1.0 }, { 0.30, 0.70, 0.07, 0.6, 1.4 }, { 0.55, 0.30, 0.12, 0.2, 0.8 },
		{ 0.80, 0.60, 0.08, 0.9, 1.2 }, { 0.65, 0.85, 0.06, 0.3, 1.6 }, { 0.20, 0.45, 0.05, 0.8, 1.1 },
		{ 0.90, 0.15, 0.09, 0.4, 0.9 }, { 0.45, 0.55, 0.04, 0.0, 1.8 }, { 0.05, 0.85, 0.08, 0.7, 1.3 },
		{ 0.70, 0.40, 0.05, 0.5, 1.5 }, { 0.35, 0.10, 0.06, 0.2, 1.0 }, { 0.95, 0.90, 0.07, 0.1, 0.7 },
		{ 0.50, 0.95, 0.09, 0.6, 1.2 }, { 0.25, 0.30, 0.03, 0.9, 2.0 } };

	get_size( from, &w, &h );
	paint_blur( cr, from, 0.5 * g, 1.0 + 0.03 * e, 1 );
	paint_blur( cr, to, 0.5 * g, 1.03 - 0.03 * e, window( p, 0.3, 0.7 ) );
	cairo_set_operator( cr, CAIRO_OPERATOR_SCREEN );
	for( i = 0; i < 14; i++ )
	{
		gdouble x = w * ( spot[i][0] + ( p - 0.5 ) * 0.25 * spot[i][4] );
		gdouble y = h * ( spot[i][1] - ( p - 0.5 ) * 0.08 * spot[i][4] );
		gdouble r = MIN( w, h ) * spot[i][2] * ( 1.2 + 0.6 * g ), c = spot[i][3];

		cairo_arc( cr, x, y, r, 0, 2 * G_PI );
		cairo_set_source_rgba( cr, 1.0 - 0.5 * c, 0.75 + 0.1 * c, 0.45 + 0.5 * c, 0.42 * g );
		cairo_fill( cr );
	}
	cairo_set_operator( cr, CAIRO_OPERATOR_OVER );
}

/* A bright diagonal band of light sweeps across and leaves the next picture */
void img_c_light_sweep( cairo_t *cr, cairo_surface_t *from, cairo_surface_t *to, gdouble p )
{
	gdouble          w, h, e = ease( p ), pos, bw;
	cairo_pattern_t *pat;

	get_size( from, &w, &h );
	pos = -0.3 + 1.6 * e;           /* position of the band along the diagonal */
	bw = 0.18;
	paint_xf( cr, from, 1, 0, 0, 0, 1 );
	/* the next picture behind the band */
	cairo_save( cr );
	cairo_move_to( cr, 0, 0 );
	cairo_line_to( cr, ( w + h ) * pos, 0 );
	cairo_line_to( cr, ( w + h ) * pos - h, h );
	cairo_line_to( cr, 0, h );
	cairo_close_path( cr );
	cairo_clip( cr );
	paint_xf( cr, to, 1, 0, 0, 0, 1 );
	cairo_restore( cr );
	cairo_set_operator( cr, CAIRO_OPERATOR_SCREEN );
	{
		/* along the normal of the edge (x + y = constant), centred on it */
		gdouble c = ( w + h ) * pos - h, d = ( w + h ) * bw;   /* edge: x + y = (w+h)*pos at y=0 -> x+y = c+h */
		gdouble t0 = c + h - d, t1 = c + h + d;
		pat = cairo_pattern_create_linear( t0 / 2, t0 / 2, t1 / 2, t1 / 2 );
	}
	cairo_pattern_add_color_stop_rgba( pat, 0.0, 1, 0.95, 0.85, 0 );
	cairo_pattern_add_color_stop_rgba( pat, 0.45, 1, 0.95, 0.85, 0.75 );
	cairo_pattern_add_color_stop_rgba( pat, 0.5, 1, 1, 1, 0.95 );
	cairo_pattern_add_color_stop_rgba( pat, 0.55, 1, 0.95, 0.85, 0.75 );
	cairo_pattern_add_color_stop_rgba( pat, 1.0, 1, 0.95, 0.85, 0 );
	cairo_set_source( cr, pat );
	cairo_rectangle( cr, 0, 0, w, h );
	cairo_fill( cr );
	cairo_pattern_destroy( pat );
	cairo_set_operator( cr, CAIRO_OPERATOR_OVER );
}

/* The colours split (red / blue shift) while the picture slides to the next */
void img_c_prism( cairo_t *cr, cairo_surface_t *from, cairo_surface_t *to, gdouble p )
{
	gdouble w, h, e = ease( p ), g = sin( p * G_PI ), d, a = window( p, 0.35, 0.65 );
	cairo_surface_t *src = p < 0.5 ? from : to;
	gdouble z = p < 0.5 ? 1.0 + 0.06 * e : 1.06 - 0.06 * e;
	gint k;

	get_size( from, &w, &h );
	d = w * 0.04 * g;
	paint_xf( cr, from, 1.0 + 0.06 * e, 0, 0, 0, 1 );
	paint_xf( cr, to, 1.06 - 0.06 * e, 0, 0, 0, a );
	if( g < 0.02 )
		return;
	/* red and blue ghosts pulled apart, strongest in the middle */
	for( k = 0; k < 2; k++ )
	{
		cairo_save( cr );
		cairo_push_group( cr );
		cairo_set_operator( cr, CAIRO_OPERATOR_SOURCE );
		paint_xf( cr, src, z, 0, k ? d : -d, 0, 1 );
		cairo_set_operator( cr, CAIRO_OPERATOR_MULTIPLY );
		if( k )
			cairo_set_source_rgb( cr, 0.05, 0.35, 1 );
		else
			cairo_set_source_rgb( cr, 1, 0.05, 0.15 );
		cairo_paint( cr );
		cairo_pop_group_to_source( cr );
		cairo_set_operator( cr, CAIRO_OPERATOR_SCREEN );
		cairo_paint_with_alpha( cr, 0.6 * g );
		cairo_restore( cr );
	}
}

/* Classic cinema cut: fade to black and up again on the next picture */
void img_c_dip_black( cairo_t *cr, cairo_surface_t *from, cairo_surface_t *to, gdouble p )
{
	cairo_set_source_rgb( cr, 0, 0, 0 );
	cairo_paint( cr );
	if( p < 0.5 )
		paint_xf( cr, from, 1.0 + 0.02 * p, 0, 0, 0, 1.0 - ease( p / 0.5 ) );
	else
		paint_xf( cr, to, 1.02 - 0.02 * p, 0, 0, 0, ease( ( p - 0.5 ) / 0.5 ) );
}
