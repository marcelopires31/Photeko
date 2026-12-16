/*
 * my_effects.c - an example Photeko effect pack
 *
 * Copy this folder, rename things, write your transitions and run
 * make-pack.sh to get the .zip that Photeko installs
 * (menu > Slideshow > Effect packs...).
 */

#include "photeko-pack.h"

/* 1. The list of transitions: the family name, then one line per effect
 *    with its title, its function and its number (inside the range of
 *    pack.ini). */
PHOTEKO_PACK_BEGIN( "My effects", 1 )
	PHOTEKO_PACK_EFFECT( "Soft Wipe", my_soft_wipe, 1900 )
PHOTEKO_PACK_END

/* 2. The transitions. @from is the picture leaving, @to the one arriving,
 *    @p goes from 0 to 1. Draw the whole frame on @cr. */
PHOTEKO_EFFECT( my_soft_wipe )
{
	gdouble w, h, edge, x;
	cairo_pattern_t *mask;

	pk_size( from, &w, &h );
	edge = w * 0.25;                       /* width of the soft border */
	x = -edge + ( w + 2 * edge ) * pk_ease( p );

	/* the old picture underneath */
	cairo_set_source_surface( cr, from, 0, 0 );
	cairo_paint( cr );

	/* the new one on top, seen through a mask that moves to the right */
	mask = cairo_pattern_create_linear( x - edge, 0, x + edge, 0 );
	cairo_pattern_add_color_stop_rgba( mask, 0, 0, 0, 0, 1 );
	cairo_pattern_add_color_stop_rgba( mask, 1, 0, 0, 0, 0 );
	cairo_set_source_surface( cr, to, 0, 0 );
	cairo_mask( cr, mask );
	cairo_pattern_destroy( mask );
}
