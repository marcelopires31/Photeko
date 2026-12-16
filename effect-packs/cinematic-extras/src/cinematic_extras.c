/*
 * cinematic_extras.c - "Cinematic Extras", an effect pack for Photeko
 *
 *   1000  Whip Pan      a fast sideways camera move, blurred by its speed
 *   1001  Spin Zoom     the old picture spins away into the new one
 *   1002  Luma Fade     the bright parts of the new picture come first
 *   1003  Shake Impact  a punch-in with a flash and a shake that settles
 *
 * This file is free software under the GNU GPL, version 2 or later.
 */

#include <string.h>
#include "photeko-pack.h"

PHOTEKO_PACK_BEGIN( "Cinematic Extras", 4 )
	PHOTEKO_PACK_EFFECT( "Whip Pan",     cx_whip_pan,     1000 )
	PHOTEKO_PACK_EFFECT( "Spin Zoom",    cx_spin_zoom,    1001 )
	PHOTEKO_PACK_EFFECT( "Luma Fade",    cx_luma_fade,    1002 )
	PHOTEKO_PACK_EFFECT( "Shake Impact", cx_shake_impact, 1003 )
PHOTEKO_PACK_END

/* ---- Whip Pan -------------------------------------------------------------- *
 * Both pictures slide left as one strip; the faster the move, the more copies
 * of each are painted along it, which reads as motion blur. */
PHOTEKO_EFFECT( cx_whip_pan )
{
	gdouble w, h, e, speed, off;
	gint    k, n;

	pk_size( from, &w, &h );
	e = pk_ease( p );
	off = -e * w;                              /* where the strip is */
	speed = 30.0 * p * ( 1.0 - p );            /* 0 at both ends, top in the middle */
	n = 1 + (gint)speed;                       /* copies for the blur */

	cairo_set_source_rgb( cr, 0, 0, 0 );
	cairo_paint( cr );
	for( k = 0; k < n; k++ )
	{
		gdouble d = n > 1 ? ( (gdouble)k / ( n - 1 ) - 0.5 ) * speed * w * 0.012 : 0;
		gdouble a = 1.0 / ( k + 1 );          /* running average of the copies */

		cairo_save( cr );
		cairo_push_group( cr );
		cairo_set_source_surface( cr, from, off + d, 0 );
		cairo_paint( cr );
		cairo_set_source_surface( cr, to, off + w + d, 0 );
		cairo_paint( cr );
		cairo_pop_group_to_source( cr );
		cairo_paint_with_alpha( cr, a );
		cairo_restore( cr );
	}
	if( p >= 1.0 )
	{
		cairo_set_source_surface( cr, to, 0, 0 );
		cairo_paint( cr );
	}
}

/* ---- Spin Zoom --------------------------------------------------------------- *
 * The old picture turns and grows as it fades; the new one comes from turned
 * and small to straight and full. */
PHOTEKO_EFFECT( cx_spin_zoom )
{
	gdouble e = pk_ease( p ), a = pk_window( p, 0.25, 0.75 );

	cairo_set_source_rgb( cr, 0, 0, 0 );
	cairo_paint( cr );
	pk_paint( cr, from, 1.0 + 1.2 * e, e * G_PI * 0.5, 0, 0, 1.0 - a );
	pk_paint( cr, to, 0.4 + 0.6 * e, ( e - 1.0 ) * G_PI * 0.5, 0, 0, a );
	if( p >= 1.0 )
		pk_paint( cr, to, 1.0, 0, 0, 0, 1.0 );
}

/* ---- Luma Fade ----------------------------------------------------------------- *
 * Each pixel of the new picture appears when the progress passes its own
 * brightness: highlights first, shadows last, with a soft edge. */
PHOTEKO_EFFECT( cx_luma_fade )
{
	gint w = cairo_image_surface_get_width( to ), h = cairo_image_surface_get_height( to );
	gint y, x, ts, ms;
	cairo_surface_t *mask;
	guchar *td, *md;
	const gdouble soft = 0.25;
	gdouble level = p * ( 1.0 + soft );

	cairo_set_source_surface( cr, from, 0, 0 );
	cairo_paint( cr );
	if( p <= 0.0 )
		return;
	if( p >= 1.0 || cairo_image_surface_get_format( to ) == CAIRO_FORMAT_INVALID ||
		! cairo_image_surface_get_data( to ) )
	{
		cairo_set_source_surface( cr, to, 0, 0 );
		cairo_paint_with_alpha( cr, p );
		return;
	}

	cairo_surface_flush( to );
	mask = cairo_image_surface_create( CAIRO_FORMAT_A8, w, h );
	td = cairo_image_surface_get_data( to );
	md = cairo_image_surface_get_data( mask );
	ts = cairo_image_surface_get_stride( to );
	ms = cairo_image_surface_get_stride( mask );
	for( y = 0; y < h; y++ )
	{
		const guint32 *row = (const guint32 *)( td + y * ts );
		guchar *mrow = md + y * ms;

		for( x = 0; x < w; x++ )
		{
			guint32 v = row[x];
			gdouble l = ( 0.299 * ( ( v >> 16 ) & 0xff ) + 0.587 * ( ( v >> 8 ) & 0xff ) +
						  0.114 * ( v & 0xff ) ) / 255.0;
			gdouble a = ( level - ( 1.0 - l ) ) / soft;    /* bright: 1 - l small */

			mrow[x] = (guchar)( CLAMP( a, 0.0, 1.0 ) * 255 );
		}
	}
	cairo_surface_mark_dirty( mask );
	cairo_set_source_surface( cr, to, 0, 0 );
	cairo_mask_surface( cr, mask, 0, 0 );
	cairo_surface_destroy( mask );
}

/* ---- Shake Impact ---------------------------------------------------------------- *
 * The old picture pushes in, a white flash hides the cut, and the new picture
 * lands with a shake that dies away. */
PHOTEKO_EFFECT( cx_shake_impact )
{
	gdouble w, h;

	pk_size( from, &w, &h );
	cairo_set_source_rgb( cr, 0, 0, 0 );
	cairo_paint( cr );
	if( p < 0.4 )
	{
		gdouble t = p / 0.4;
		pk_paint( cr, from, 1.0 + 0.18 * t * t, 0, 0, 0, 1.0 );
	}
	else
	{
		gdouble t = ( p - 0.4 ) / 0.6;              /* 0..1 after the cut */
		gdouble amp = ( 1.0 - t ) * ( 1.0 - t ) * w * 0.03;
		gdouble dx = amp * sin( t * 38.0 ), dy = amp * 0.6 * cos( t * 31.0 );
		gdouble rot = ( 1.0 - t ) * ( 1.0 - t ) * 0.02 * sin( t * 27.0 );

		if( p >= 1.0 )
			dx = dy = rot = 0;
		pk_paint( cr, to, 1.0 + 0.06 * ( 1.0 - t ) + ( p >= 1.0 ? 0 : 0.01 ), rot, dx, dy, 1.0 );
		if( p >= 1.0 )
			pk_paint( cr, to, 1.0, 0, 0, 0, 1.0 );
	}
	/* the flash around the cut */
	{
		gdouble f = 1.0 - fabs( p - 0.4 ) / 0.12;
		if( f > 0 )
		{
			cairo_set_source_rgba( cr, 1, 1, 1, f * 0.9 );
			cairo_paint( cr );
		}
	}
}
