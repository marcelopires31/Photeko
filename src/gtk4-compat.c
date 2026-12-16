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

#include "gtk4-compat.h"

/* gtk4-compat.h redefines these names to call the real functions, so
 * undo that for the implementation file. */
#undef gtk_window_new
#undef gtk_scrolled_window_new
#undef gtk_entry_set_max_length
#undef gtk_image_new_from_icon_name
#undef gtk_file_chooser_set_current_folder
#undef gtk_file_chooser_get_current_folder
#undef gtk_file_chooser_set_filename
#undef gtk_color_button_set_use_alpha
#define GTK_TOGGLE_BUTTON_REAL(x) \
	( G_TYPE_CHECK_INSTANCE_CAST( (x), GTK_TYPE_TOGGLE_BUTTON, GtkToggleButton ) )

/* ====================================================================== *
 * Main loop
 * ====================================================================== */
static GMainLoop *img_main_loop = NULL;

void
gtk_main( void )
{
	img_main_loop = g_main_loop_new( NULL, FALSE );
	g_main_loop_run( img_main_loop );
	g_main_loop_unref( img_main_loop );
	img_main_loop = NULL;
}

void
gtk_main_quit( void )
{
	if( img_main_loop )
		g_main_loop_quit( img_main_loop );
}

/* ====================================================================== *
 * Containers
 * ====================================================================== */
void
gtk_container_add( GtkWidget *container, GtkWidget *child )
{
	if( GTK_IS_BOX( container ) )
	{
		/* Items of the menu bar sit next to each other; they must not stretch */
		if( g_object_get_data( G_OBJECT( container ), "img-menubar" ) )
			gtk_widget_set_hexpand( child, FALSE );
		gtk_box_append( GTK_BOX( container ), child );
	}
	else if( GTK_IS_WINDOW( container ) )
		gtk_window_set_child( GTK_WINDOW( container ), child );
	else if( GTK_IS_FRAME( container ) )
		gtk_frame_set_child( GTK_FRAME( container ), child );
	else if( GTK_IS_SCROLLED_WINDOW( container ) )
		gtk_scrolled_window_set_child( GTK_SCROLLED_WINDOW( container ), child );
	else if( GTK_IS_VIEWPORT( container ) )
		gtk_viewport_set_child( GTK_VIEWPORT( container ), child );
	else if( GTK_IS_BUTTON( container ) )
		gtk_button_set_child( GTK_BUTTON( container ), child );
	else if( GTK_IS_POPOVER( container ) )
		gtk_popover_set_child( GTK_POPOVER( container ), child );
	else if( GTK_IS_EXPANDER( container ) )
		gtk_expander_set_child( GTK_EXPANDER( container ), child );
	else if( GTK_IS_OVERLAY( container ) )
		gtk_overlay_set_child( GTK_OVERLAY( container ), child );
	else
		g_warning( "gtk_container_add: unsupported container %s",
				   G_OBJECT_TYPE_NAME( container ) );
}

void
gtk_container_remove( GtkWidget *container, GtkWidget *child )
{
	if( GTK_IS_BOX( container ) )
		gtk_box_remove( GTK_BOX( container ), child );
	else if( GTK_IS_WINDOW( container ) )
		gtk_window_set_child( GTK_WINDOW( container ), NULL );
	else if( GTK_IS_FRAME( container ) )
		gtk_frame_set_child( GTK_FRAME( container ), NULL );
	else if( GTK_IS_SCROLLED_WINDOW( container ) )
		gtk_scrolled_window_set_child( GTK_SCROLLED_WINDOW( container ), NULL );
	else if( GTK_IS_VIEWPORT( container ) )
		gtk_viewport_set_child( GTK_VIEWPORT( container ), NULL );
	else if( GTK_IS_BUTTON( container ) )
		gtk_button_set_child( GTK_BUTTON( container ), NULL );
	else if( GTK_IS_GRID( container ) )
		gtk_grid_remove( GTK_GRID( container ), child );
	else
		g_warning( "gtk_container_remove: unsupported container %s",
				   G_OBJECT_TYPE_NAME( container ) );
}

void
gtk_container_set_border_width( GtkWidget *container, guint width )
{
	gtk_widget_set_margin_top(    container, width );
	gtk_widget_set_margin_bottom( container, width );
	gtk_widget_set_margin_start(  container, width );
	gtk_widget_set_margin_end(    container, width );
}

static void
img_pack( GtkBox *box, GtkWidget *child, gboolean expand, gboolean fill,
		  guint padding )
{
	GtkOrientation o = gtk_orientable_get_orientation( GTK_ORIENTABLE( box ) );

	if( o == GTK_ORIENTATION_HORIZONTAL )
	{
		gtk_widget_set_hexpand( child, expand );
		gtk_widget_set_halign( child, fill ? GTK_ALIGN_FILL : GTK_ALIGN_START );
		if( padding )
		{
			gtk_widget_set_margin_start( child, padding );
			gtk_widget_set_margin_end( child, padding );
		}
	}
	else
	{
		gtk_widget_set_vexpand( child, expand );
		gtk_widget_set_valign( child, fill ? GTK_ALIGN_FILL : GTK_ALIGN_START );
		if( padding )
		{
			gtk_widget_set_margin_top( child, padding );
			gtk_widget_set_margin_bottom( child, padding );
		}
	}
}

void
gtk_box_pack_start( GtkBox *box, GtkWidget *child, gboolean expand,
					gboolean fill, guint padding )
{
	img_pack( box, child, expand, fill, padding );
	gtk_box_append( box, child );
}

void
gtk_box_pack_end( GtkBox *box, GtkWidget *child, gboolean expand,
				  gboolean fill, guint padding )
{
	GtkOrientation o = gtk_orientable_get_orientation( GTK_ORIENTABLE( box ) );

	img_pack( box, child, expand, fill, padding );
	if( ! expand )
	{
		/* Keep the widget at the far end of the box. */
		if( o == GTK_ORIENTATION_HORIZONTAL )
			gtk_widget_set_halign( child, GTK_ALIGN_END );
		else
			gtk_widget_set_valign( child, GTK_ALIGN_END );
	}
	gtk_box_append( box, child );
}

static void
img_show_recursive( GtkWidget *widget )
{
	GtkWidget *child;

	/* Popovers (menus, combo box popups) must stay hidden until popped up. */
	if( GTK_IS_POPOVER( widget ) ||
		g_object_get_data( G_OBJECT( widget ), "img-no-show-all" ) )
		return;

	if( ! gtk_widget_get_visible( widget ) )
		gtk_widget_set_visible( widget, TRUE );
	for( child = gtk_widget_get_first_child( widget );
		 child; child = gtk_widget_get_next_sibling( child ) )
		img_show_recursive( child );
}

void
gtk_widget_show_all( GtkWidget *widget )
{
	if( GTK_IS_WINDOW( widget ) )
	{
		img_show_recursive( widget );
		return;
	}
	img_show_recursive( widget );
}

void
gtk_widget_destroy( GtkWidget *widget )
{
	GtkWidget *parent;

	if( ! widget )
		return;

	if( GTK_IS_WINDOW( widget ) )
	{
		gtk_window_destroy( GTK_WINDOW( widget ) );
		return;
	}

	parent = gtk_widget_get_parent( widget );
	if( parent )
	{
		if( GTK_IS_BOX( parent ) )
			gtk_box_remove( GTK_BOX( parent ), widget );
		else if( GTK_IS_GRID( parent ) )
			gtk_grid_remove( GTK_GRID( parent ), widget );
		else
			gtk_widget_unparent( widget );
	}
	else
		g_object_unref( widget );
}

gboolean
gtk_widget_hide_on_delete( GtkWidget *widget )
{
	gtk_widget_set_visible( widget, FALSE );
	return( TRUE );
}

void
gtk_window_get_size( GtkWindow *window, gint *width, gint *height )
{
	gint w = gtk_widget_get_width( GTK_WIDGET( window ) );
	gint h = gtk_widget_get_height( GTK_WIDGET( window ) );

	if( w <= 1 || h <= 1 )
		gtk_window_get_default_size( window, &w, &h );
	if( width )
		*width = w;
	if( height )
		*height = h;
}

/* ====================================================================== *
 * Modal dialog run (gtk_dialog_run was removed from GTK 4)
 * ====================================================================== */
typedef struct
{
	GMainLoop *loop;
	gint       response;
}
	RunData;

static void
run_response_cb( GtkDialog *dialog, gint response, gpointer data )
{
	RunData *rd = data;

	(void)dialog;
	rd->response = response;
	if( g_main_loop_is_running( rd->loop ) )
		g_main_loop_quit( rd->loop );
}

static gboolean
run_close_cb( GtkWindow *window, gpointer data )
{
	RunData *rd = data;

	(void)window;
	rd->response = GTK_RESPONSE_DELETE_EVENT;
	if( g_main_loop_is_running( rd->loop ) )
		g_main_loop_quit( rd->loop );
	return( TRUE ); /* the caller destroys the dialog */
}

gint
gtk_dialog_run( GtkDialog *dialog )
{
	RunData rd;
	gulong  id_response, id_close;

	rd.loop     = g_main_loop_new( NULL, FALSE );
	rd.response = GTK_RESPONSE_NONE;

	g_object_ref( dialog );
	gtk_window_set_modal( GTK_WINDOW( dialog ), TRUE );
	id_response = g_signal_connect( dialog, "response",
									G_CALLBACK( run_response_cb ), &rd );
	id_close = g_signal_connect( dialog, "close-request",
								 G_CALLBACK( run_close_cb ), &rd );
	gtk_window_present( GTK_WINDOW( dialog ) );

	g_main_loop_run( rd.loop );

	g_signal_handler_disconnect( dialog, id_response );
	g_signal_handler_disconnect( dialog, id_close );
	g_main_loop_unref( rd.loop );
	g_object_unref( dialog );

	return( rd.response );
}

/* ====================================================================== *
 * GtkTable -> GtkGrid
 * ====================================================================== */
GtkWidget *
gtk_table_new( guint rows, guint columns, gboolean homogeneous )
{
	GtkWidget *grid = gtk_grid_new();

	(void)rows;
	(void)columns;
	gtk_grid_set_row_homogeneous( GTK_GRID( grid ), homogeneous );
	gtk_grid_set_column_homogeneous( GTK_GRID( grid ), homogeneous );
	return( grid );
}

void
gtk_table_attach( GtkWidget *table, GtkWidget *child,
				  guint left, guint right, guint top, guint bottom,
				  GtkAttachOptions xoptions, GtkAttachOptions yoptions,
				  guint xpadding, guint ypadding )
{
	gtk_widget_set_hexpand( child, ( xoptions & GTK_EXPAND ) != 0 );
	gtk_widget_set_vexpand( child, ( yoptions & GTK_EXPAND ) != 0 );
	gtk_widget_set_halign( child, ( xoptions & GTK_FILL ) ? GTK_ALIGN_FILL : GTK_ALIGN_START );
	gtk_widget_set_valign( child, ( yoptions & GTK_FILL ) ? GTK_ALIGN_FILL : GTK_ALIGN_CENTER );
	if( xpadding )
	{
		gtk_widget_set_margin_start( child, xpadding );
		gtk_widget_set_margin_end( child, xpadding );
	}
	if( ypadding )
	{
		gtk_widget_set_margin_top( child, ypadding );
		gtk_widget_set_margin_bottom( child, ypadding );
	}
	gtk_grid_attach( GTK_GRID( table ), child, left, top,
					 MAX( 1, (gint)right - (gint)left ),
					 MAX( 1, (gint)bottom - (gint)top ) );
}

void
gtk_table_set_row_spacings( GtkWidget *table, guint spacing )
{
	gtk_grid_set_row_spacing( GTK_GRID( table ), spacing );
}

void
gtk_table_set_col_spacings( GtkWidget *table, guint spacing )
{
	gtk_grid_set_column_spacing( GTK_GRID( table ), spacing );
}

void
gtk_frame_set_shadow_type( GtkFrame *frame, GtkShadowType type )
{
	(void)frame;
	(void)type;
}

void
gtk_viewport_set_shadow_type( GtkViewport *viewport, GtkShadowType type )
{
	(void)viewport;
	(void)type;
}

void
gtk_scrolled_window_set_shadow_type( GtkScrolledWindow *sw, GtkShadowType type )
{
	gtk_scrolled_window_set_has_frame( sw, type != GTK_SHADOW_NONE );
}

/* ====================================================================== *
 * Icons
 * ====================================================================== */
/* Themes such as Adwaita only ship symbolic variants of many standard icons:
 * fall back to "<name>-symbolic" when the plain name is missing. */
GtkWidget *
img_image_new_from_icon_name( const gchar *name )
{
	GtkIconTheme *theme = gtk_icon_theme_get_for_display( gdk_display_get_default() );

	if( ! gtk_icon_theme_has_icon( theme, name ) )
	{
		gchar *symbolic = g_strconcat( name, "-symbolic", NULL );
		GtkWidget *image;

		if( gtk_icon_theme_has_icon( theme, symbolic ) )
		{
			image = (gtk_image_new_from_icon_name)( symbolic );
			g_free( symbolic );
			return( image );
		}
		g_free( symbolic );
	}
	return( (gtk_image_new_from_icon_name)( name ) );
}

GdkPixbuf *
img_icon_theme_load_icon( GtkIconTheme *theme, const gchar *name, gint size )
{
	GtkIconPaintable *paintable;
	GFile            *file;
	GdkPixbuf        *pixbuf = NULL;

	paintable = gtk_icon_theme_lookup_icon( theme, name, NULL, size, 1,
											GTK_TEXT_DIR_NONE, 0 );
	if( ! paintable )
		return( NULL );

	file = gtk_icon_paintable_get_file( paintable );
	if( file )
	{
		gchar *path = g_file_get_path( file );

		if( path )
		{
			pixbuf = gdk_pixbuf_new_from_file_at_size( path, size, size, NULL );
			g_free( path );
		}
		g_object_unref( file );
	}
	g_object_unref( paintable );
	return( pixbuf );
}

/* ====================================================================== *
 * File chooser
 * ====================================================================== */
gchar *
gtk_file_chooser_get_filename( GtkFileChooser *chooser )
{
	GFile *file = gtk_file_chooser_get_file( chooser );
	gchar *path = NULL;

	if( file )
	{
		path = g_file_get_path( file );
		g_object_unref( file );
	}
	return( path );
}

GSList *
gtk_file_chooser_get_filenames( GtkFileChooser *chooser )
{
	GListModel *files = gtk_file_chooser_get_files( chooser );
	GSList     *list = NULL;
	guint       i, n;

	if( ! files )
		return( NULL );

	n = g_list_model_get_n_items( files );
	for( i = 0; i < n; i++ )
	{
		GFile *file = g_list_model_get_item( files, i );
		gchar *path = g_file_get_path( file );

		if( path )
			list = g_slist_prepend( list, path );
		g_object_unref( file );
	}
	g_object_unref( files );
	return( g_slist_reverse( list ) );
}

/* ====================================================================== *
 * Accelerators (GtkShortcutController)
 * ====================================================================== */
typedef struct
{
	GtkWidget       *item;
	guint            key;
	GdkModifierType  mods;
	GtkShortcut     *shortcut;
}
	AccelEntry;

struct _GtkAccelGroup
{
	GtkShortcutController *controller;
	GList                 *entries; /* AccelEntry */
};

GtkAccelGroup *
gtk_accel_group_new( void )
{
	GtkAccelGroup *group = g_new0( GtkAccelGroup, 1 );

	group->controller = GTK_SHORTCUT_CONTROLLER( gtk_shortcut_controller_new() );
	gtk_shortcut_controller_set_scope( group->controller,
									   GTK_SHORTCUT_SCOPE_GLOBAL );
	g_object_ref_sink( group->controller );
	return( group );
}

void
img_window_add_accel_group( GtkWindow *window, GtkAccelGroup *group )
{
	gtk_widget_add_controller( GTK_WIDGET( window ),
							   GTK_EVENT_CONTROLLER( g_object_ref( group->controller ) ) );
}

static void img_menu_item_set_accel_text( GtkWidget *item, guint key, GdkModifierType mods );
static void img_menu_item_activate_from_accel( GtkWidget *item );

static gboolean
accel_activated( GtkWidget *widget, GVariant *args, gpointer data )
{
	(void)widget;
	(void)args;
	if( gtk_widget_is_sensitive( GTK_WIDGET( data ) ) )
		img_menu_item_activate_from_accel( GTK_WIDGET( data ) );
	return( TRUE );
}

void
gtk_widget_add_accelerator( GtkWidget *widget, const gchar *signal,
							GtkAccelGroup *group, guint key,
							GdkModifierType mods, guint flags )
{
	AccelEntry *entry;
	GtkShortcut *shortcut;

	(void)signal;
	(void)flags;

	shortcut = gtk_shortcut_new( gtk_keyval_trigger_new( key, mods ),
								 gtk_callback_action_new( accel_activated, widget, NULL ) );
	gtk_shortcut_controller_add_shortcut( group->controller,
										  g_object_ref( shortcut ) );

	entry = g_new0( AccelEntry, 1 );
	entry->item = widget;
	entry->key = key;
	entry->mods = mods;
	entry->shortcut = shortcut;
	group->entries = g_list_prepend( group->entries, entry );

	img_menu_item_set_accel_text( widget, key, mods );
}

gboolean
gtk_widget_remove_accelerator( GtkWidget *widget, GtkAccelGroup *group,
							   guint key, GdkModifierType mods )
{
	GList *l;

	for( l = group->entries; l; l = l->next )
	{
		AccelEntry *entry = l->data;

		if( entry->item == widget && entry->key == key && entry->mods == mods )
		{
			gtk_shortcut_controller_remove_shortcut( group->controller,
													 entry->shortcut );
			g_object_unref( entry->shortcut );
			group->entries = g_list_remove( group->entries, entry );
			g_free( entry );
			img_menu_item_set_accel_text( widget, 0, 0 );
			return( TRUE );
		}
	}
	return( FALSE );
}

/* ====================================================================== *
 * Menu item widget
 *
 * A GtkBox subclass holding a label (plus optional accelerator text and
 * check mark) that emits "activate" when clicked, and "toggled" for check
 * and radio kinds.  Items with a submenu own a GtkPopover.
 * ====================================================================== */
#define IMG_TYPE_MENU_ITEM (img_menu_item_get_type())
G_DECLARE_FINAL_TYPE( ImgMenuItem, img_menu_item, IMG, MENU_ITEM, GtkBox )

typedef enum { ITEM_NORMAL, ITEM_CHECK, ITEM_RADIO } ItemKind;

typedef struct
{
	GSList *members;
}
	RadioGroup;

struct _ImgMenuItem
{
	GtkBox      parent;
	GtkWidget  *mark;
	GtkWidget  *label;
	GtkWidget  *accel_label;
	GtkWidget  *popover;
	GtkWidget  *arrow;
	ItemKind    kind;
	gboolean    active;
	RadioGroup *group;
};

G_DEFINE_FINAL_TYPE( ImgMenuItem, img_menu_item, GTK_TYPE_BOX )

enum { SIGNAL_ACTIVATE, SIGNAL_TOGGLED, N_SIGNALS };
static guint item_signals[N_SIGNALS];

static void
img_menu_item_dispose( GObject *object )
{
	ImgMenuItem *item = IMG_MENU_ITEM( object );

	if( item->popover )
	{
		gtk_widget_unparent( item->popover );
		item->popover = NULL;
	}
	if( item->group )
	{
		item->group->members = g_slist_remove( item->group->members, item );
		if( ! item->group->members )
			g_free( item->group );
		item->group = NULL;
	}
	G_OBJECT_CLASS( img_menu_item_parent_class )->dispose( object );
}

static void
img_menu_item_class_init( ImgMenuItemClass *klass )
{
	G_OBJECT_CLASS( klass )->dispose = img_menu_item_dispose;

	item_signals[SIGNAL_ACTIVATE] =
		g_signal_new( "activate", G_TYPE_FROM_CLASS( klass ),
					  G_SIGNAL_RUN_FIRST | G_SIGNAL_ACTION,
					  0, NULL, NULL, NULL, G_TYPE_NONE, 0 );
	item_signals[SIGNAL_TOGGLED] =
		g_signal_new( "toggled", G_TYPE_FROM_CLASS( klass ),
					  G_SIGNAL_RUN_FIRST,
					  0, NULL, NULL, NULL, G_TYPE_NONE, 0 );
}

static void
img_menu_item_update_mark( ImgMenuItem *item )
{
	if( item->kind == ITEM_NORMAL )
		return;
	gtk_label_set_text( GTK_LABEL( item->mark ),
						item->active ? ( item->kind == ITEM_RADIO ? "\xE2\x97\x8F"
																  : "\xE2\x9C\x93" )
									 : "" );
}

static void
img_menu_item_set_active( ImgMenuItem *item, gboolean active )
{
	GSList *l;

	if( item->active == active )
		return;

	if( item->kind == ITEM_RADIO && active && item->group )
	{
		/* Deactivate the previously active member first. */
		for( l = item->group->members; l; l = l->next )
		{
			ImgMenuItem *other = l->data;

			if( other != item && other->active )
			{
				other->active = FALSE;
				img_menu_item_update_mark( other );
				g_signal_emit( other, item_signals[SIGNAL_TOGGLED], 0 );
			}
		}
	}
	item->active = active;
	img_menu_item_update_mark( item );
	g_signal_emit( item, item_signals[SIGNAL_TOGGLED], 0 );
}

static void
img_menu_item_close_popovers( GtkWidget *widget )
{
	GtkWidget *popover;

	while( ( popover = gtk_widget_get_ancestor( widget, GTK_TYPE_POPOVER ) ) )
	{
		gtk_popover_popdown( GTK_POPOVER( popover ) );
		widget = gtk_widget_get_parent( popover );
		if( ! widget )
			break;
	}
}

static void
img_menu_item_activate( ImgMenuItem *item )
{
	GtkWidget *w = GTK_WIDGET( item );

	if( item->popover )
	{
		GtkWidget *parent = gtk_widget_get_parent( w );
		gboolean   in_bar = parent &&
			g_object_get_data( G_OBJECT( parent ), "img-menubar" ) != NULL;

		gtk_popover_set_position( GTK_POPOVER( item->popover ),
								  in_bar ? GTK_POS_BOTTOM : GTK_POS_RIGHT );
		gtk_popover_popup( GTK_POPOVER( item->popover ) );
		return;
	}

	img_menu_item_close_popovers( w );

	if( item->kind == ITEM_CHECK )
		img_menu_item_set_active( item, ! item->active );
	else if( item->kind == ITEM_RADIO )
		img_menu_item_set_active( item, TRUE );

	g_signal_emit( item, item_signals[SIGNAL_ACTIVATE], 0 );
}

static void
img_menu_item_activate_from_accel( GtkWidget *item )
{
	if( IMG_IS_MENU_ITEM( item ) )
		img_menu_item_activate( IMG_MENU_ITEM( item ) );
	else
		g_signal_emit_by_name( item, "clicked" );
}

static void
item_released_cb( GtkGestureClick *gesture, gint n_press, gdouble x, gdouble y,
				  gpointer data )
{
	GtkWidget *w = GTK_WIDGET( data );

	(void)gesture;
	(void)n_press;
	if( x >= 0 && y >= 0 &&
		x <= gtk_widget_get_width( w ) && y <= gtk_widget_get_height( w ) &&
		gtk_widget_is_sensitive( w ) )
		img_menu_item_activate( IMG_MENU_ITEM( w ) );
}

static void
img_menu_item_init( ImgMenuItem *item )
{
	GtkGesture *click;
	GtkWidget  *w = GTK_WIDGET( item );

	gtk_orientable_set_orientation( GTK_ORIENTABLE( item ), GTK_ORIENTATION_HORIZONTAL );
	gtk_box_set_spacing( GTK_BOX( item ), 8 );
	gtk_widget_add_css_class( w, "img-menuitem" );
	gtk_widget_set_hexpand( w, TRUE );

	item->mark = gtk_label_new( "" );
	gtk_label_set_width_chars( GTK_LABEL( item->mark ), 1 );
	gtk_widget_set_visible( item->mark, FALSE );
	gtk_box_append( GTK_BOX( item ), item->mark );

	item->label = gtk_label_new_with_mnemonic( "" );
	gtk_label_set_xalign( GTK_LABEL( item->label ), 0.0 );
	gtk_widget_set_hexpand( item->label, TRUE );
	gtk_box_append( GTK_BOX( item ), item->label );

	item->accel_label = gtk_label_new( "" );
	gtk_widget_add_css_class( item->accel_label, "dim-label" );
	gtk_widget_set_visible( item->accel_label, FALSE );
	gtk_box_append( GTK_BOX( item ), item->accel_label );

	click = gtk_gesture_click_new();
	gtk_gesture_single_set_button( GTK_GESTURE_SINGLE( click ), GDK_BUTTON_PRIMARY );
	g_signal_connect( click, "released", G_CALLBACK( item_released_cb ), item );
	gtk_widget_add_controller( w, GTK_EVENT_CONTROLLER( click ) );
}

static void
img_menu_item_set_accel_text( GtkWidget *widget, guint key, GdkModifierType mods )
{
	ImgMenuItem *item;

	if( ! IMG_IS_MENU_ITEM( widget ) )
		return;
	item = IMG_MENU_ITEM( widget );

	if( key )
	{
		gchar *text = gtk_accelerator_get_label( key, mods );

		gtk_label_set_text( GTK_LABEL( item->accel_label ), text );
		gtk_widget_set_visible( item->accel_label, TRUE );
		g_free( text );
	}
	else
		gtk_widget_set_visible( item->accel_label, FALSE );
}

GtkWidget *
gtk_menu_item_new_with_mnemonic( const gchar *label )
{
	ImgMenuItem *item = g_object_new( IMG_TYPE_MENU_ITEM, NULL );

	gtk_label_set_text_with_mnemonic( GTK_LABEL( item->label ), label );
	return( GTK_WIDGET( item ) );
}

GtkWidget *
gtk_check_menu_item_new_with_label( const gchar *label )
{
	ImgMenuItem *item = IMG_MENU_ITEM( gtk_menu_item_new_with_mnemonic( label ) );

	item->kind = ITEM_CHECK;
	gtk_widget_set_visible( item->mark, TRUE );
	return( GTK_WIDGET( item ) );
}

void
gtk_check_menu_item_set_active( GtkWidget *item, gboolean active )
{
	img_menu_item_set_active( IMG_MENU_ITEM( item ), active );
}

gboolean
gtk_check_menu_item_get_active( GtkWidget *item )
{
	return( IMG_MENU_ITEM( item )->active );
}

static GtkWidget *
radio_new( RadioGroup *group, const gchar *label )
{
	ImgMenuItem *item = IMG_MENU_ITEM( gtk_menu_item_new_with_mnemonic( label ) );

	item->kind = ITEM_RADIO;
	gtk_widget_set_visible( item->mark, TRUE );
	if( ! group )
		group = g_new0( RadioGroup, 1 );
	item->group = group;
	group->members = g_slist_append( group->members, item );

	/* The first member of a group starts selected, like GtkRadioMenuItem. */
	if( g_slist_length( group->members ) == 1 )
	{
		item->active = TRUE;
		img_menu_item_update_mark( item );
	}
	return( GTK_WIDGET( item ) );
}

GtkWidget *
gtk_radio_menu_item_new_with_label( GSList *group, const gchar *label )
{
	RadioGroup *rg = NULL;

	if( group )
		rg = IMG_MENU_ITEM( group->data )->group;
	return( radio_new( rg, label ) );
}

GtkWidget *
gtk_radio_menu_item_new_with_label_from_widget( GtkWidget *member,
												const gchar *label )
{
	return( radio_new( member ? IMG_MENU_ITEM( member )->group : NULL, label ) );
}

GSList *
gtk_radio_menu_item_get_group( GtkWidget *item )
{
	return( IMG_MENU_ITEM( item )->group->members );
}

GtkWidget *
gtk_menu_bar_new( void )
{
	GtkWidget *bar = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 0 );

	gtk_widget_add_css_class( bar, "img-menubar" );
	g_object_set_data( G_OBJECT( bar ), "img-menubar", GINT_TO_POINTER( 1 ) );
	return( bar );
}

GtkWidget *
gtk_menu_new( void )
{
	GtkWidget *menu = gtk_box_new( GTK_ORIENTATION_VERTICAL, 0 );

	gtk_widget_add_css_class( menu, "img-menu" );
	return( menu );
}

GtkWidget *
gtk_separator_menu_item_new( void )
{
	GtkWidget *sep = gtk_separator_new( GTK_ORIENTATION_HORIZONTAL );

	gtk_widget_set_margin_top( sep, 3 );
	gtk_widget_set_margin_bottom( sep, 3 );
	return( sep );
}

void
gtk_menu_item_set_submenu( GtkWidget *widget, GtkWidget *menu )
{
	ImgMenuItem *item = IMG_MENU_ITEM( widget );

	if( ! item->popover )
	{
		item->popover = gtk_popover_new();
		gtk_popover_set_has_arrow( GTK_POPOVER( item->popover ), FALSE );
		gtk_widget_add_css_class( item->popover, "menu" );
		gtk_widget_set_parent( item->popover, widget );
	}
	gtk_popover_set_child( GTK_POPOVER( item->popover ), menu );

	/* Arrow showing that this entry opens a sub menu */
	if( ! item->arrow )
	{
		item->arrow = gtk_image_new_from_icon_name( "go-next-symbolic" );
		gtk_box_append( GTK_BOX( item ), item->arrow );
	}
}

void
gtk_menu_shell_append( GtkWidget *shell, GtkWidget *child )
{
	gtk_box_append( GTK_BOX( shell ), child );
}

/* ====================================================================== *
 * Toolbar
 * ====================================================================== */
GtkWidget *
gtk_toolbar_new( void )
{
	GtkWidget *bar = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 2 );

	gtk_widget_add_css_class( bar, "toolbar" );
	return( bar );
}

void
gtk_toolbar_insert( GtkWidget *toolbar, GtkWidget *item, gint pos )
{
	(void)pos;
	gtk_box_append( GTK_BOX( toolbar ), item );
}

GtkWidget *
gtk_tool_button_new( GtkWidget *icon_widget, const gchar *label )
{
	GtkWidget *button = gtk_button_new();

	gtk_widget_add_css_class( button, "flat" );
	if( icon_widget )
		gtk_button_set_child( GTK_BUTTON( button ), icon_widget );
	else if( label && *label )
		gtk_button_set_label( GTK_BUTTON( button ), label );
	return( button );
}

void
gtk_tool_button_set_icon_widget( GtkWidget *button, GtkWidget *icon )
{
	gtk_button_set_child( GTK_BUTTON( button ), icon );
}

GtkWidget *
gtk_tool_item_new( void )
{
	GtkWidget *box = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 0 );

	gtk_widget_set_valign( box, GTK_ALIGN_CENTER );
	return( box );
}

GtkWidget *
gtk_separator_tool_item_new( void )
{
	GtkWidget *sep = gtk_separator_new( GTK_ORIENTATION_VERTICAL );

	gtk_widget_set_margin_start( sep, 4 );
	gtk_widget_set_margin_end( sep, 4 );
	return( sep );
}


void
img_entry_set_max_length( GtkWidget *entry, gint max )
{
	GtkEditable *delegate;

	if( GTK_IS_EDITABLE( entry ) &&
		( delegate = gtk_editable_get_delegate( GTK_EDITABLE( entry ) ) ) &&
		GTK_IS_TEXT( delegate ) )
		gtk_entry_buffer_set_max_length( gtk_text_get_buffer( GTK_TEXT( delegate ) ), max );
	else if( GTK_IS_TEXT( entry ) )
		gtk_entry_buffer_set_max_length( gtk_text_get_buffer( GTK_TEXT( entry ) ), max );
}

/* ====================================================================== *
 * Toggle / check / radio buttons
 * ====================================================================== */
gboolean
img_toggle_get_active( GtkWidget *widget )
{
	if( GTK_IS_CHECK_BUTTON( widget ) )
		return( gtk_check_button_get_active( GTK_CHECK_BUTTON( widget ) ) );
	return( (gtk_toggle_button_get_active)( GTK_TOGGLE_BUTTON_REAL( widget ) ) );
}

void
img_toggle_set_active( GtkWidget *widget, gboolean active )
{
	if( GTK_IS_CHECK_BUTTON( widget ) )
		gtk_check_button_set_active( GTK_CHECK_BUTTON( widget ), active );
	else
		(gtk_toggle_button_set_active)( GTK_TOGGLE_BUTTON_REAL( widget ), active );
}

GtkWidget *
gtk_radio_button_new_with_mnemonic( GSList *group, const gchar *label )
{
	GtkWidget *button = gtk_check_button_new_with_mnemonic( label );

	if( group )
		gtk_check_button_set_group( GTK_CHECK_BUTTON( button ),
									GTK_CHECK_BUTTON( group->data ) );
	return( button );
}

GtkWidget *
gtk_radio_button_new_with_mnemonic_from_widget( GtkWidget *member,
												const gchar *label )
{
	GtkWidget *button = gtk_check_button_new_with_mnemonic( label );

	if( member )
		gtk_check_button_set_group( GTK_CHECK_BUTTON( button ),
									GTK_CHECK_BUTTON( member ) );
	return( button );
}

/* ====================================================================== *
 * GdkColor -> GdkRGBA
 * ====================================================================== */
GtkWidget *
gtk_color_button_new_with_color( const GdkColor *color )
{
	GtkWidget *button = gtk_color_button_new();

	gtk_color_button_set_color( GTK_COLOR_BUTTON( button ), color );
	return( button );
}

void
gtk_color_button_set_color( GtkColorButton *button, const GdkColor *color )
{
	GdkRGBA rgba;

	gtk_color_chooser_get_rgba( GTK_COLOR_CHOOSER( button ), &rgba );
	rgba.red   = color->red   / 65535.0;
	rgba.green = color->green / 65535.0;
	rgba.blue  = color->blue  / 65535.0;
	gtk_color_chooser_set_rgba( GTK_COLOR_CHOOSER( button ), &rgba );
}

void
gtk_color_button_get_color( GtkColorButton *button, GdkColor *color )
{
	GdkRGBA rgba;

	gtk_color_chooser_get_rgba( GTK_COLOR_CHOOSER( button ), &rgba );
	color->pixel = 0;
	color->red   = (guint16)( rgba.red   * 65535.0 + 0.5 );
	color->green = (guint16)( rgba.green * 65535.0 + 0.5 );
	color->blue  = (guint16)( rgba.blue  * 65535.0 + 0.5 );
}

void
gtk_color_button_set_alpha( GtkColorButton *button, guint16 alpha )
{
	GdkRGBA rgba;

	gtk_color_chooser_get_rgba( GTK_COLOR_CHOOSER( button ), &rgba );
	rgba.alpha = alpha / 65535.0;
	gtk_color_chooser_set_rgba( GTK_COLOR_CHOOSER( button ), &rgba );
}

guint16
gtk_color_button_get_alpha( GtkColorButton *button )
{
	GdkRGBA rgba;

	gtk_color_chooser_get_rgba( GTK_COLOR_CHOOSER( button ), &rgba );
	return( (guint16)( rgba.alpha * 65535.0 + 0.5 ) );
}

gchar *
gdk_color_to_string( const GdkColor *color )
{
	return( g_strdup_printf( "#%04x%04x%04x", color->red, color->green,
							 color->blue ) );
}

/* ====================================================================== *
 * File chooser helpers
 * ====================================================================== */
gboolean
img_file_chooser_set_folder( GtkFileChooser *chooser, const gchar *path )
{
	GFile   *file = g_file_new_for_path( path );
	gboolean ret = (gtk_file_chooser_set_current_folder)( chooser, file, NULL );

	g_object_unref( file );
	return( ret );
}

gchar *
img_file_chooser_get_folder( GtkFileChooser *chooser )
{
	GFile *file = gtk_file_chooser_get_current_folder( chooser );
	gchar *path = NULL;

	if( file )
	{
		path = g_file_get_path( file );
		g_object_unref( file );
	}
	return( path );
}

gboolean
img_file_chooser_set_filename( GtkFileChooser *chooser, const gchar *path )
{
	GFile   *file = g_file_new_for_path( path );
	gboolean ret = gtk_file_chooser_set_file( chooser, file, NULL );

	g_object_unref( file );
	return( ret );
}

/* ====================================================================== *
 * Rich text (GTK 3 compatible "GTKTEXTBUFFERCONTENTS-0001" format)
 * ====================================================================== */
#define RICH_HEADER     "GTKTEXTBUFFERCONTENTS-0001"
#define RICH_HEADER_LEN 26

static void
rich_append_text( GString *out, const GtkTextIter *start, const GtkTextIter *end )
{
	gchar *text = gtk_text_iter_get_text( start, end );
	gchar *esc = g_markup_escape_text( text, -1 );

	g_string_append( out, esc );
	g_free( esc );
	g_free( text );
}

static void
rich_color_attr( GString *xml, GtkTextTag *tag, const gchar *set_prop,
				 const gchar *rgba_prop, const gchar *attr )
{
	gboolean set = FALSE;
	GdkRGBA *rgba = NULL;

	g_object_get( tag, set_prop, &set, rgba_prop, &rgba, NULL );
	if( set && rgba )
		g_string_append_printf( xml,
			"   <attr name=\"%s\" type=\"GdkColor\" value=\"%x:%x:%x\" />\n", attr,
			(guint)( rgba->red   * 65535.0 + 0.5 ),
			(guint)( rgba->green * 65535.0 + 0.5 ),
			(guint)( rgba->blue  * 65535.0 + 0.5 ) );
	if( rgba )
		gdk_rgba_free( rgba );
}

/* Writes the <attr> lines for the tags Photeko creates. */
static void
rich_tag_attrs( GString *xml, GtkTextTag *tag, const gchar *name )
{
	if( ! g_strcmp0( name, "bold" ) )
		g_string_append( xml, "   <attr name=\"weight\" type=\"gint\" value=\"700\" />\n" );
	else if( ! g_strcmp0( name, "italic" ) )
		g_string_append( xml, "   <attr name=\"style\" type=\"PangoStyle\" value=\"PANGO_STYLE_ITALIC\" />\n" );
	else if( ! g_strcmp0( name, "underline" ) )
		g_string_append( xml, "   <attr name=\"underline\" type=\"PangoUnderline\" value=\"PANGO_UNDERLINE_SINGLE\" />\n" );
	else if( ! g_strcmp0( name, "foreground" ) )
		rich_color_attr( xml, tag, "foreground-set", "foreground-rgba", "foreground-gdk" );
	else if( ! g_strcmp0( name, "background" ) )
		rich_color_attr( xml, tag, "background-set", "background-rgba", "background-gdk" );
}

guint8 *
img_text_buffer_serialize( GtkTextBuffer *buffer, gsize *length )
{
	GtkTextIter  start, end, pos, next;
	GString     *tags_xml = g_string_new( NULL );
	GString     *body = g_string_new( NULL );
	GString     *out;
	GHashTable  *used = g_hash_table_new( g_str_hash, g_str_equal );
	GtkTextTagTable *table = gtk_text_buffer_get_tag_table( buffer );

	gtk_text_buffer_get_bounds( buffer, &start, &end );
	pos = start;

	/* Walk the text in runs that have the same set of tags. */
	while( ! gtk_text_iter_equal( &pos, &end ) )
	{
		GSList *tags, *l;
		gint    open = 0;

		next = pos;
		if( ! gtk_text_iter_forward_to_tag_toggle( &next, NULL ) ||
			gtk_text_iter_compare( &next, &end ) > 0 )
			next = end;

		tags = gtk_text_iter_get_tags( &pos );
		for( l = tags; l; l = l->next )
		{
			gchar *name = NULL;

			g_object_get( l->data, "name", &name, NULL );
			if( ! name )
				continue;
			g_string_append_printf( body, "<apply_tag name=\"%s\">", name );
			if( ! g_hash_table_contains( used, name ) )
				g_hash_table_add( used, name );
			else
				g_free( name );
			open++;
		}
		rich_append_text( body, &pos, &next );
		while( open-- )
			g_string_append( body, "</apply_tag>" );
		g_slist_free( tags );
		pos = next;
	}

	/* <tags> definitions of the tags that were used */
	{
		GHashTableIter it;
		gpointer       key;

		g_hash_table_iter_init( &it, used );
		while( g_hash_table_iter_next( &it, &key, NULL ) )
		{
			GtkTextTag *tag = gtk_text_tag_table_lookup( table, key );

			g_string_append_printf( tags_xml, "  <tag name=\"%s\" priority=\"%d\">\n",
									(gchar *)key,
									tag ? gtk_text_tag_get_priority( tag ) : 0 );
			if( tag )
				rich_tag_attrs( tags_xml, tag, key );
			g_string_append( tags_xml, "  </tag>\n" );
			g_free( key );
		}
	}
	g_hash_table_destroy( used );

	{
		GString *xml = g_string_new( NULL );
		guint32  be;

		g_string_append( xml, " <text_view_markup>\n" );
		if( tags_xml->len )
			g_string_append_printf( xml, " <tags>\n%s </tags>\n", tags_xml->str );
		g_string_append_printf( xml, "<text>%s</text>\n</text_view_markup>\n",
								body->str );

		out = g_string_new_len( RICH_HEADER, RICH_HEADER_LEN );
		be = GUINT32_TO_BE( (guint32)xml->len );
		g_string_append_len( out, (const gchar *)&be, 4 );
		g_string_append_len( out, xml->str, xml->len );
		g_string_free( xml, TRUE );
	}
	g_string_free( tags_xml, TRUE );
	g_string_free( body, TRUE );

	if( length )
		*length = out->len;
	return( (guint8 *)g_string_free( out, FALSE ) );
}

typedef struct
{
	GtkTextBuffer *buffer;
	GPtrArray     *stack;   /* names of the currently open apply_tag */
	gboolean       in_text;
	gchar         *cur_tag; /* <tag name="..."> being read */
}
	RichParse;

/* Parses "rrrr:gggg:bbbb" (unpadded hex, 16 bit per channel) */
static gboolean
rich_parse_color( const gchar *value, GdkRGBA *rgba )
{
	guint r, g, b;

	if( sscanf( value, "%x:%x:%x", &r, &g, &b ) != 3 )
		return( FALSE );
	rgba->red   = MIN( r, 0xffff ) / 65535.0;
	rgba->green = MIN( g, 0xffff ) / 65535.0;
	rgba->blue  = MIN( b, 0xffff ) / 65535.0;
	rgba->alpha = 1.0;
	return( TRUE );
}

static void
rich_start( GMarkupParseContext *ctx, const gchar *element,
			const gchar **names, const gchar **values, gpointer data,
			GError **error )
{
	RichParse *p = data;

	(void)ctx;
	(void)error;
	if( ! g_strcmp0( element, "text" ) )
		p->in_text = TRUE;
	else if( ! g_strcmp0( element, "tag" ) )
	{
		gint i;

		g_free( p->cur_tag );
		p->cur_tag = NULL;
		for( i = 0; names[i]; i++ )
			if( ! g_strcmp0( names[i], "name" ) )
				p->cur_tag = g_strdup( values[i] );
	}
	else if( ! g_strcmp0( element, "attr" ) && p->cur_tag )
	{
		const gchar *aname = NULL, *avalue = NULL;
		gint         i;

		for( i = 0; names[i]; i++ )
		{
			if( ! g_strcmp0( names[i], "name" ) )
				aname = values[i];
			else if( ! g_strcmp0( names[i], "value" ) )
				avalue = values[i];
		}
		if( aname && avalue &&
			( ! g_strcmp0( aname, "foreground-gdk" ) ||
			  ! g_strcmp0( aname, "background-gdk" ) ) )
		{
			GdkRGBA     rgba;
			GtkTextTag *tag = gtk_text_tag_table_lookup(
					gtk_text_buffer_get_tag_table( p->buffer ), p->cur_tag );

			if( tag && rich_parse_color( avalue, &rgba ) )
				g_object_set( tag,
							  ! g_strcmp0( aname, "foreground-gdk" ) ? "foreground-rgba"
																	 : "background-rgba",
							  &rgba, NULL );
		}
	}
	else if( p->in_text && ! g_strcmp0( element, "apply_tag" ) )
	{
		gint i;

		for( i = 0; names[i]; i++ )
			if( ! g_strcmp0( names[i], "name" ) )
				g_ptr_array_add( p->stack, g_strdup( values[i] ) );
	}
}

static void
rich_end( GMarkupParseContext *ctx, const gchar *element, gpointer data,
		  GError **error )
{
	RichParse *p = data;

	(void)ctx;
	(void)error;
	if( ! g_strcmp0( element, "text" ) )
		p->in_text = FALSE;
	else if( p->in_text && ! g_strcmp0( element, "apply_tag" ) &&
			 p->stack->len )
		g_ptr_array_remove_index( p->stack, p->stack->len - 1 );
}

static void
rich_text( GMarkupParseContext *ctx, const gchar *text, gsize len,
		   gpointer data, GError **error )
{
	RichParse *p = data;
	GtkTextIter iter;
	gint        offset;
	guint       i;

	(void)ctx;
	(void)error;
	if( ! p->in_text || ! len )
		return;

	gtk_text_buffer_get_end_iter( p->buffer, &iter );
	offset = gtk_text_iter_get_offset( &iter );
	gtk_text_buffer_insert( p->buffer, &iter, text, (gint)len );

	for( i = 0; i < p->stack->len; i++ )
	{
		GtkTextIter a, b;

		gtk_text_buffer_get_iter_at_offset( p->buffer, &a, offset );
		gtk_text_buffer_get_end_iter( p->buffer, &b );
		if( gtk_text_tag_table_lookup( gtk_text_buffer_get_tag_table( p->buffer ),
									   g_ptr_array_index( p->stack, i ) ) )
			gtk_text_buffer_apply_tag_by_name( p->buffer,
											   g_ptr_array_index( p->stack, i ),
											   &a, &b );
	}
}

gboolean
img_text_buffer_deserialize( GtkTextBuffer *buffer, const guint8 *data,
							 gsize length )
{
	static const GMarkupParser parser = { rich_start, rich_end, rich_text, NULL, NULL };
	RichParse            p;
	GMarkupParseContext *ctx;
	guint32              be;
	gsize                xml_len;
	gboolean             ok;

	if( length < RICH_HEADER_LEN + 4 ||
		memcmp( data, RICH_HEADER, RICH_HEADER_LEN ) )
		return( FALSE );

	memcpy( &be, data + RICH_HEADER_LEN, 4 );
	xml_len = GUINT32_FROM_BE( be );
	if( xml_len > length - RICH_HEADER_LEN - 4 )
		xml_len = length - RICH_HEADER_LEN - 4;

	p.buffer = buffer;
	p.stack = g_ptr_array_new_with_free_func( g_free );
	p.in_text = FALSE;
	p.cur_tag = NULL;

	gtk_text_buffer_set_text( buffer, "", 0 );
	ctx = g_markup_parse_context_new( &parser, 0, &p, NULL );
	ok = g_markup_parse_context_parse( ctx,
			(const gchar *)data + RICH_HEADER_LEN + 4, (gssize)xml_len, NULL ) &&
		 g_markup_parse_context_end_parse( ctx, NULL );
	g_markup_parse_context_free( ctx );
	g_ptr_array_free( p.stack, TRUE );
	g_free( p.cur_tag );
	return( ok );
}

/* ====================================================================== *
 * Initialisation: CSS for the menu replacement
 * ====================================================================== */
void
img_compat_init( void )
{
	GtkCssProvider *css = gtk_css_provider_new();

	gtk_css_provider_load_from_string( css,
		".img-menuitem { padding: 5px 10px; border-radius: 4px; }\n"
		".img-menuitem:hover { background: alpha(currentColor, 0.10); }\n"
		".img-menuitem:disabled { opacity: 0.45; }\n"
		".img-menubar { padding: 0 4px; }\n"
		".img-menu { padding: 3px; }\n"
		".img-section { padding: 8px 10px; border-radius: 8px;\n"
		"               background: alpha(currentColor, 0.04); }\n"
		".img-section > title { margin-bottom: 4px; }\n"
		".img-section.locked arrow { min-width: 0; min-height: 0; opacity: 0; margin: 0; -gtk-icon-size: 0; }\n"
		"stackswitcher button { padding: 5px 4px; min-width: 0; }\n" );
	gtk_style_context_add_provider_for_display( gdk_display_get_default(),
												GTK_STYLE_PROVIDER( css ),
												GTK_STYLE_PROVIDER_PRIORITY_APPLICATION );
	g_object_unref( css );
}
