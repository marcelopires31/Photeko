/*
 * Photeko - video categories. See category.h
 */
#include <string.h>
#include <glib/gi18n.h>
#include "category.h"

static gint current_category = IMG_CAT_SOCIAL;

gint
img_category_get( void )
{
	return( current_category );
}

void
img_category_set( gint cat )
{
	current_category = CLAMP( cat, 0, IMG_CAT_COUNT - 1 );
}

const gchar *
img_category_name( gint cat )
{
	switch( cat )
	{
		case IMG_CAT_SOCIAL:   return( _("Social networks and news") );
		case IMG_CAT_ACADEMIC: return( _("School and academic work") );
		case IMG_CAT_PERSONAL: return( _("Personal, family and trips") );
		default:               return( _("Everything (show all options)") );
	}
}

const gchar *
img_category_hint( gint cat )
{
	switch( cat )
	{
		case IMG_CAT_SOCIAL:
			return( _("Vertical and square formats, news and quote templates, dynamic transitions.") );
		case IMG_CAT_ACADEMIC:
			return( _("Class and report formats, title and reference templates, calm transitions.") );
		case IMG_CAT_PERSONAL:
			return( _("Memories, birthdays and trips: date and place templates, all kinds of transitions.") );
		default:
			return( _("Shows every format, template and transition.") );
	}
}

gboolean
img_category_allows_mask( gint mask )
{
	if( current_category == IMG_CAT_ALL )
		return( TRUE );
	return( ( mask & ( 1 << current_category ) ) != 0 );
}

static gboolean
in_list( const gchar *name, const gchar * const *list )
{
	for( ; *list; list++ )
		if( strcmp( name, *list ) == 0 )
			return( TRUE );
	return( FALSE );
}

gboolean
img_category_allows_transition( const gchar *family, gint id )
{
	static const gchar * const social[]   = { "Modern", "Cinematic", "Push Wipe", "Insert", "Wave", "Rochade",
											  "Box Wipe", "Bar Wipe", NULL };
	static const gchar * const academic[] = { "Push Wipe", "Bar Wipe", NULL };
	/* Calm ones from the Modern family: Smooth Fade, Dip to Black, Dip to White,
	 * Glide Left, Glide Right, Cross Zoom */
	static const gint calm[] = { 100, 101, 102, 105, 106, 112 };
	gint i;

	if( ! family )
		return( TRUE );
	/* effect packs were installed on purpose: always offered */
	if( id >= 1000 )
		return( TRUE );

	switch( current_category )
	{
		case IMG_CAT_SOCIAL:
			return( in_list( family, social ) );
		case IMG_CAT_ACADEMIC:
			if( strcmp( family, "Modern" ) == 0 )
			{
				for( i = 0; i < (gint)G_N_ELEMENTS( calm ); i++ )
					if( calm[i] == id )
						return( TRUE );
				return( FALSE );
			}
			if( strcmp( family, "Cinematic" ) == 0 )
				return( id == 113 );      /* Blur Dissolve only */
			return( in_list( family, academic ) );
		default:
			return( TRUE );     /* personal and "everything" */
	}
}
