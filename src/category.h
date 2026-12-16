/*
 * Photeko - video categories ("what kind of video are you making?").
 * The category decides which destinations, templates and transitions the
 * program offers.
 */
#ifndef __IMG_CATEGORY_H__
#define __IMG_CATEGORY_H__

#include <glib.h>

enum
{
	IMG_CAT_SOCIAL   = 0,   /* social networks and news posts   */
	IMG_CAT_ACADEMIC = 1,   /* classes, reports, theses          */
	IMG_CAT_PERSONAL = 2,   /* family, trips, memories           */
	IMG_CAT_ALL      = 3,   /* no filter                         */
	IMG_CAT_COUNT    = 4
};

/* Bit masks used in the template and destination tables */
#define IMG_CATM_SOCIAL   ( 1 << IMG_CAT_SOCIAL )
#define IMG_CATM_ACADEMIC ( 1 << IMG_CAT_ACADEMIC )
#define IMG_CATM_PERSONAL ( 1 << IMG_CAT_PERSONAL )
#define IMG_CATM_ALL      ( IMG_CATM_SOCIAL | IMG_CATM_ACADEMIC | IMG_CATM_PERSONAL )

gint         img_category_get( void );
void         img_category_set( gint cat );
const gchar *img_category_name( gint cat );
const gchar *img_category_hint( gint cat );

/* TRUE if @mask (a combination of IMG_CATM_*) is allowed in the current category */
gboolean img_category_allows_mask( gint mask );

/* Transitions: family name as shown in the list and transition id */
gboolean img_category_allows_transition( const gchar *family, gint id );

#endif
