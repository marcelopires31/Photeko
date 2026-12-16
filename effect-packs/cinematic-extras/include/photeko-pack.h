/*
 * photeko-pack.h - helpers for writing Photeko effect packs
 *
 * A Photeko transition is a C function:
 *
 *     void my_effect( cairo_t *cr, cairo_surface_t *from,
 *                     cairo_surface_t *to, gdouble p );
 *
 *   cr    where to draw: the whole video frame, as big as @from
 *   from  the picture that is leaving (the end of the previous slide)
 *   to    the picture that is arriving (the start of this slide)
 *   p     how far the transition has gone, from 0.0 (only @from) to 1.0
 *         (only @to). At 1.0 the frame must be exactly @to.
 *
 * The plugin tells Photeko about its transitions with img_get_plugin_info()
 * (see the PHOTEKO_PACK macros below). Each transition has a number; a pack
 * uses only the numbers of the range written in its pack.ini ("ids"), from
 * 1000 up. Numbers are saved in projects: never change them once published.
 *
 * This header is free to copy, change and use in any pack.
 */

#ifndef PHOTEKO_PACK_H
#define PHOTEKO_PACK_H

#include <cairo.h>
#include <glib.h>
#include <math.h>

/* ---- telling Photeko what the pack has ---------------------------------- *
 *
 *   PHOTEKO_PACK_BEGIN( "My Family", 2 )
 *       PHOTEKO_PACK_EFFECT( "Soft Wipe", my_soft_wipe, 1000 )
 *       PHOTEKO_PACK_EFFECT( "Big Zoom",  my_big_zoom,  1001 )
 *   PHOTEKO_PACK_END
 *
 * The family name is the title of the group in the transition list: it
 * must not be the name of another family ("Modern", "Cinematic"...). */

#define PHOTEKO_PACK_BEGIN( family, count )                                  \
	G_MODULE_EXPORT void img_get_plugin_info( gchar **group, gchar ***trans ) \
	{                                                                         \
		gint _i = 0;                                                          \
		*group = (gchar *)( family );                                         \
		*trans = g_new( gchar *, 3 * ( count ) + 1 );

#define PHOTEKO_PACK_EFFECT( title, func, id )                               \
		(*trans)[_i++] = (gchar *)( title );                                  \
		(*trans)[_i++] = (gchar *)#func;                                      \
		(*trans)[_i++] = GINT_TO_POINTER( id );

#define PHOTEKO_PACK_END                                                     \
		(*trans)[_i++] = NULL;                                                \
	}

/* Every transition function must be visible to Photeko */
#define PHOTEKO_EFFECT( func ) \
	G_MODULE_EXPORT void func( cairo_t *cr, cairo_surface_t *from, cairo_surface_t *to, gdouble p )

#ifndef G_MODULE_EXPORT
#define G_MODULE_EXPORT __attribute__((visibility("default")))
#endif

/* ---- helpers ------------------------------------------------------------- */

/* Size of a picture */
static inline void
pk_size( cairo_surface_t *s, gdouble *w, gdouble *h )
{
	*w = cairo_image_surface_get_width( s );
	*h = cairo_image_surface_get_height( s );
}

/* Smooth start and end: 0 -> 0, 1 -> 1 */
static inline gdouble
pk_ease( gdouble t )
{
	t = CLAMP( t, 0.0, 1.0 );
	return( t * t * t * ( t * ( t * 6 - 15 ) + 10 ) );
}

/* 0 before @a, 1 after @b, smooth in between */
static inline gdouble
pk_window( gdouble t, gdouble a, gdouble b )
{
	return( pk_ease( ( t - a ) / ( b - a ) ) );
}

/* Paints @s scaled by @zoom around the centre, turned by @angle (radians),
 * moved by @dx, @dy (pixels), with @alpha (0..1) */
static inline void
pk_paint( cairo_t *cr, cairo_surface_t *s, gdouble zoom, gdouble angle,
		  gdouble dx, gdouble dy, gdouble alpha )
{
	gdouble w, h;

	pk_size( s, &w, &h );
	cairo_save( cr );
	cairo_translate( cr, w / 2 + dx, h / 2 + dy );
	cairo_rotate( cr, angle );
	cairo_scale( cr, zoom, zoom );
	cairo_translate( cr, -w / 2, -h / 2 );
	cairo_set_source_surface( cr, s, 0, 0 );
	cairo_pattern_set_extend( cairo_get_source( cr ), CAIRO_EXTEND_PAD );
	if( alpha >= 1.0 )
		cairo_paint( cr );
	else
		cairo_paint_with_alpha( cr, alpha );
	cairo_restore( cr );
}

#endif
