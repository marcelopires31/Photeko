/*
 * Photeko - brand kit: logo watermark, accent colour and font.
 * Saved for the user (not per project) in ~/.config/photeko/brand.ini.
 * Only "show the logo" is stored in each project.
 */
#ifndef __IMG_BRAND_H__
#define __IMG_BRAND_H__

#include <gtk/gtk.h>
#include "photeko.h"

/* Opens the Brand kit dialog */
void img_brand_dialog( GtkMenuItem *item, img_window_struct *img );

/* Draws the logo in a corner of a frame of w x h pixels (does nothing when off) */
void img_brand_draw_logo( cairo_t *cr, gint w, gint h );

/* The logo dragged in the preview: its place in this project */
void    img_brand_logo_set_rect( gdouble W, gdouble H, gdouble x, gdouble y, gdouble w );
void    img_brand_geom_reset( void );
void    img_brand_geom_save( GKeyFile *kf );
void    img_brand_geom_load( GKeyFile *kf );
gdouble img_brand_opacity( void );

/* Per-project switch */
gboolean img_brand_get_show( void );
void     img_brand_set_show( gboolean on );

/* Accent colour and font of the kit, for new templates */
void img_brand_apply_to_slide( slide_struct *slide );

/* Check box + button for the Effects tab */
GtkWidget *img_brand_quick_panel_new( img_window_struct *img );
void img_brand_quick_update( void );

#endif
