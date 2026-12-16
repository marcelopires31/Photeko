/*
 *  Copyright (c) 2009-2020 Giuseppe Torelli <colossus73@gmail.com>
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 */

/*
 * Transition picker.
 *
 * A menu button that shows the current transition and opens a grid of
 * thumbnails grouped by family. The thumbnails animate while the pointer is
 * over them. The widget works on top of the (hidden) combo box that owns the
 * transitions model, so every existing code path that reads or changes the
 * combo keeps working: choosing an entry just activates the matching row.
 */

#include <glib/gi18n.h>
#include "photeko.h"
#include "transition-picker.h"
#include "category.h"

#define THUMB_SCALE 2   /* the stock icons are only 27x18 pixels */

/* Columns of the transitions model (see _gtk_combo_box_new_text) */
enum
{
	COL_PIXBUF = 0,
	COL_TEXT   = 1,
	COL_ID     = 3,
	COL_ANIM   = 4,
	COL_NAME   = 6
};

typedef struct
{
	GtkWidget *combo;
	GtkWidget *image;   /* thumbnail shown on the button */
	GtkWidget *label;   /* "Family - Name" shown on the button */
}
	Picker;

/* State of one thumbnail button of the grid */
typedef struct
{
	GtkWidget          *image;
	GdkTexture         *still;
	GdkPixbufAnimation *anim;
	GdkPixbufAnimationIter *iter;
	guint               timeout;
}
	Thumb;

static GdkPixbuf *
img_scaled( GdkPixbuf *src )
{
	if( ! src )
		return( NULL );
	return( gdk_pixbuf_scale_simple( src,
				gdk_pixbuf_get_width( src )  * THUMB_SCALE,
				gdk_pixbuf_get_height( src ) * THUMB_SCALE,
				GDK_INTERP_NEAREST ) );
}

static GdkTexture *
img_scaled_texture( GdkPixbuf *src )
{
	GdkPixbuf  *big = img_scaled( src );
	GdkTexture *tex;

	if( ! big )
		return( NULL );
	tex = gdk_texture_new_for_pixbuf( big );
	g_object_unref( big );
	return( tex );
}

static GtkWidget *
img_thumb_picture_new( void )
{
	GtkWidget *pic = gtk_picture_new();

	gtk_picture_set_can_shrink( GTK_PICTURE( pic ), FALSE );
	gtk_widget_set_size_request( pic, 27 * THUMB_SCALE, 18 * THUMB_SCALE );
	return( pic );
}

static void
img_picture_set( GtkWidget *pic, GdkTexture *tex )
{
	gtk_picture_set_paintable( GTK_PICTURE( pic ), tex ? GDK_PAINTABLE( tex ) : NULL );
}

/* ---------------------------------------------------------------------- *
 * Hover animation
 * ---------------------------------------------------------------------- */
static gboolean
thumb_tick( gpointer data )
{
	Thumb     *t = data;
	GdkPixbuf  *frame;
	GdkTexture *tex;
	gint        delay;

	gdk_pixbuf_animation_iter_advance( t->iter, NULL );
	frame = gdk_pixbuf_animation_iter_get_pixbuf( t->iter );
	tex = img_scaled_texture( frame );
	if( tex )
	{
		img_picture_set( t->image, tex );
		g_object_unref( tex );
	}

	delay = gdk_pixbuf_animation_iter_get_delay_time( t->iter );
	t->timeout = g_timeout_add( MAX( delay, 40 ), thumb_tick, t );
	return( G_SOURCE_REMOVE );
}

static void
thumb_stop( Thumb *t )
{
	if( t->timeout )
	{
		g_source_remove( t->timeout );
		t->timeout = 0;
	}
	g_clear_object( &t->iter );
	if( t->still )
		img_picture_set( t->image, t->still );
}

static void
thumb_enter( GtkEventControllerMotion *c, gdouble x, gdouble y, gpointer data )
{
	Thumb *t = data;

	(void)c; (void)x; (void)y;
	if( t->anim && ! t->timeout )
	{
		t->iter = gdk_pixbuf_animation_get_iter( t->anim, NULL );
		thumb_tick( t );
	}
}

static void
thumb_leave( GtkEventControllerMotion *c, gpointer data )
{
	(void)c;
	thumb_stop( data );
}

static void
thumb_free( gpointer data )
{
	Thumb *t = data;

	if( t->timeout )
		g_source_remove( t->timeout );
	g_clear_object( &t->iter );
	g_clear_object( &t->still );
	g_clear_object( &t->anim );
	g_free( t );
}

/* ---------------------------------------------------------------------- *
 * Button label
 * ---------------------------------------------------------------------- */
static void
picker_update( Picker *p )
{
	GtkTreeIter  iter, parent;
	GtkTreeModel *model;
	gchar       *text = NULL, *name = NULL, *label;
	GdkPixbuf   *pix = NULL;
	GdkTexture  *big;

	if( ! gtk_combo_box_get_active_iter( GTK_COMBO_BOX( p->combo ), &iter ) )
	{
		gtk_label_set_text( GTK_LABEL( p->label ), _("None") );
		img_picture_set( p->image, NULL );
		return;
	}

	model = gtk_combo_box_get_model( GTK_COMBO_BOX( p->combo ) );
	gtk_tree_model_get( model, &iter, COL_PIXBUF, &pix, COL_TEXT, &text,
						COL_NAME, &name, -1 );

	if( gtk_tree_model_iter_parent( model, &parent, &iter ) )
	{
		gchar *family = NULL;

		gtk_tree_model_get( model, &parent, COL_TEXT, &family, -1 );
		label = ( name && *name )
					? g_strdup_printf( "%s \xE2\x80\x93 %s", family ? family : "", name )
					: g_strdup( family ? family : "" );
		g_free( family );
	}
	else
		label = g_strdup( text ? text : _("None") );

	gtk_label_set_text( GTK_LABEL( p->label ), label );
	g_free( label );

	big = img_scaled_texture( pix );
	img_picture_set( p->image, big );
	if( big )
		g_object_unref( big );

	if( pix )
		g_object_unref( pix );
	g_free( text );
	g_free( name );
}

static void
combo_changed_cb( GtkComboBox *combo, gpointer button )
{
	Picker *p = g_object_get_data( G_OBJECT( button ), "picker" );

	(void)combo;
	if( p )
		picker_update( p );
}

/* ---------------------------------------------------------------------- *
 * Grid popover
 * ---------------------------------------------------------------------- */
typedef struct
{
	Picker      *picker;
	GtkWidget   *popover;
	GtkTreePath *path;
}
	Choice;

static void
choice_free( gpointer data )
{
	Choice *c = data;

	gtk_tree_path_free( c->path );
	g_free( c );
}

static void
choice_clicked( GtkButton *button, gpointer data )
{
	Choice      *c = data;
	GtkTreeIter  iter;
	GtkTreeModel *model = gtk_combo_box_get_model( GTK_COMBO_BOX( c->picker->combo ) );

	(void)button;
	if( gtk_tree_model_get_iter( model, &iter, c->path ) )
		gtk_combo_box_set_active_iter( GTK_COMBO_BOX( c->picker->combo ), &iter );
	gtk_popover_popdown( GTK_POPOVER( c->popover ) );
}

static GtkWidget *
choice_button_new( Picker *p, GtkWidget *popover, GtkTreeModel *model,
				   GtkTreeIter *iter, const gchar *family )
{
	GtkWidget   *button = gtk_button_new();
	Choice      *c = g_new0( Choice, 1 );
	Thumb       *t = NULL;
	GdkPixbuf   *pix = NULL;
	GdkPixbufAnimation *anim = NULL;
	gchar       *name = NULL, *text = NULL, *tip;
	GtkWidget   *image;
	GdkTexture  *big;

	gtk_tree_model_get( model, iter, COL_PIXBUF, &pix, COL_ANIM, &anim,
						COL_NAME, &name, COL_TEXT, &text, -1 );

	c->picker = p;
	c->popover = popover;
	c->path = gtk_tree_model_get_path( model, iter );
	g_object_set_data_full( G_OBJECT( button ), "choice", c, choice_free );
	g_signal_connect( button, "clicked", G_CALLBACK( choice_clicked ), c );
	gtk_widget_add_css_class( button, "flat" );

	big = img_scaled_texture( pix );
	image = img_thumb_picture_new();
	img_picture_set( image, big );
	gtk_button_set_child( GTK_BUTTON( button ), image );

	if( big && anim )
	{
		GtkEventController *motion = gtk_event_controller_motion_new();

		t = g_new0( Thumb, 1 );
		t->image = image;
		t->still = g_object_ref( big );
		t->anim = g_object_ref( anim );
		g_object_set_data_full( G_OBJECT( button ), "thumb", t, thumb_free );
		g_signal_connect( motion, "enter", G_CALLBACK( thumb_enter ), t );
		g_signal_connect( motion, "leave", G_CALLBACK( thumb_leave ), t );
		gtk_widget_add_controller( button, motion );
	}

	if( ! big )
		gtk_button_set_label( GTK_BUTTON( button ), ( name && *name ) ? name : text );

	tip = ( name && *name ) ? g_strdup_printf( "%s \xE2\x80\x93 %s", family, name )
							: g_strdup( family );
	gtk_widget_set_tooltip_text( button, tip );
	g_free( tip );

	if( big )
		g_object_unref( big );
	if( pix )
		g_object_unref( pix );
	if( anim )
		g_object_unref( anim );
	g_free( name );
	g_free( text );
	return( button );
}

static void
picker_build_popover_real( GtkMenuButton *menu_button, gpointer data )
{
	Picker       *p = data;
	GtkWidget    *popover = gtk_popover_new();
	GtkWidget    *scroll = gtk_scrolled_window_new();
	GtkWidget    *box = gtk_box_new( GTK_ORIENTATION_VERTICAL, 8 );
	GtkTreeModel *model = gtk_combo_box_get_model( GTK_COMBO_BOX( p->combo ) );
	GtkTreeIter   iter;
	gboolean      ok;

	gtk_widget_set_margin_start( box, 8 );
	gtk_widget_set_margin_end( box, 8 );
	gtk_widget_set_margin_top( box, 8 );
	gtk_widget_set_margin_bottom( box, 8 );

	for( ok = gtk_tree_model_get_iter_first( model, &iter ); ok;
		 ok = gtk_tree_model_iter_next( model, &iter ) )
	{
		gchar *family = NULL;
		gint   id = 0;

		gtk_tree_model_get( model, &iter, COL_TEXT, &family, COL_ID, &id, -1 );

		if( gtk_tree_model_iter_has_child( model, &iter ) )
		{
			GtkWidget   *title = gtk_label_new( NULL );
			GtkWidget   *flow = gtk_flow_box_new();
			GtkTreeIter  child;
			gchar       *markup = g_markup_printf_escaped( "<b>%s</b>", family ? family : "" );
			gboolean     cok;

			gtk_label_set_markup( GTK_LABEL( title ), markup );
			g_free( markup );
			gtk_label_set_xalign( GTK_LABEL( title ), 0.0 );
			gtk_box_append( GTK_BOX( box ), title );

			gtk_flow_box_set_selection_mode( GTK_FLOW_BOX( flow ), GTK_SELECTION_NONE );
			gtk_flow_box_set_homogeneous( GTK_FLOW_BOX( flow ), TRUE );
			gtk_flow_box_set_max_children_per_line( GTK_FLOW_BOX( flow ), 8 );
			gtk_flow_box_set_min_children_per_line( GTK_FLOW_BOX( flow ), 4 );

			gint shown = 0;

			for( cok = gtk_tree_model_iter_children( model, &child, &iter ); cok;
				 cok = gtk_tree_model_iter_next( model, &child ) )
			{
				gint cid = 0;

				gtk_tree_model_get( model, &child, COL_ID, &cid, -1 );
				if( ! img_category_allows_transition( family, cid ) )
					continue;
				gtk_flow_box_append( GTK_FLOW_BOX( flow ),
									 choice_button_new( p, popover, model, &child,
														family ? family : "" ) );
				shown++;
			}
			if( shown == 0 )
			{
				/* Nothing from this family in the current category */
				gtk_box_remove( GTK_BOX( box ), title );
				g_object_ref_sink( flow );
				g_object_unref( flow );
				g_free( family );
				continue;
			}
			gtk_box_append( GTK_BOX( box ), flow );
		}
		else
		{
			/* "None": a plain text button on top of the list */
			GtkWidget *button = gtk_button_new_with_label( family ? family : _("None") );
			Choice    *c = g_new0( Choice, 1 );

			c->picker = p;
			c->popover = popover;
			c->path = gtk_tree_model_get_path( model, &iter );
			g_object_set_data_full( G_OBJECT( button ), "choice", c, choice_free );
			g_signal_connect( button, "clicked", G_CALLBACK( choice_clicked ), c );
			gtk_widget_set_halign( button, GTK_ALIGN_START );
			gtk_box_append( GTK_BOX( box ), button );
		}
		g_free( family );
	}

	gtk_scrolled_window_set_child( GTK_SCROLLED_WINDOW( scroll ), box );
	gtk_scrolled_window_set_propagate_natural_width( GTK_SCROLLED_WINDOW( scroll ), TRUE );
	gtk_scrolled_window_set_max_content_height( GTK_SCROLLED_WINDOW( scroll ), 460 );
	gtk_scrolled_window_set_propagate_natural_height( GTK_SCROLLED_WINDOW( scroll ), TRUE );
	gtk_popover_set_child( GTK_POPOVER( popover ), scroll );
	gtk_menu_button_set_popover( menu_button, popover );
}

/* Build the grid only once, the first time it is needed (the plugins are
 * loaded after the window has been created) */
static void
picker_build_popover( GtkMenuButton *menu_button, gpointer data )
{
	if( ! gtk_menu_button_get_popover( menu_button ) )
		picker_build_popover_real( menu_button, data );
}

/* ---------------------------------------------------------------------- *
 * Public
 * ---------------------------------------------------------------------- */
static GtkWidget *picker_button = NULL;

GtkWidget *
img_transition_picker_new( GtkWidget *combo )
{
	GtkWidget *button = gtk_menu_button_new();
	GtkWidget *box = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 8 );
	Picker    *p = g_new0( Picker, 1 );

	picker_button = button;

	p->combo = combo;
	p->image = img_thumb_picture_new();
	p->label = gtk_label_new( _("None") );
	gtk_label_set_xalign( GTK_LABEL( p->label ), 0.0 );
	gtk_label_set_ellipsize( GTK_LABEL( p->label ), PANGO_ELLIPSIZE_END );
	gtk_widget_set_hexpand( p->label, TRUE );
	gtk_box_append( GTK_BOX( box ), p->image );
	gtk_box_append( GTK_BOX( box ), p->label );

	gtk_menu_button_set_child( GTK_MENU_BUTTON( button ), box );
	g_object_set_data_full( G_OBJECT( button ), "picker", p, g_free );
	gtk_menu_button_set_create_popup_func( GTK_MENU_BUTTON( button ),
											 picker_build_popover, p, NULL );
	gtk_widget_set_tooltip_text( button, _("Choose the transition between this slide and the previous one") );

	/* Mirror the state of the hidden combo box */
	g_signal_connect_object( combo, "changed", G_CALLBACK( combo_changed_cb ),
							 button, 0 );
	g_object_bind_property( combo, "sensitive", button, "sensitive",
							G_BINDING_SYNC_CREATE );
	picker_update( p );
	return( button );
}

/* The list depends on the video category: rebuild it the next time it opens */

void
img_transition_picker_refresh( void )
{
	if( picker_button )
		gtk_menu_button_set_popover( GTK_MENU_BUTTON( picker_button ), NULL );
}
