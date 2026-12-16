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
 * GTK 3 -> GTK 4 porting layer.
 *
 * GTK 4 removed several widgets and helpers that Photeko relied on
 * (GtkMenuBar/GtkMenuItem, GtkToolbar, GtkTable, GtkContainer, accelerator
 * groups, gtk_dialog_run, ...).  This file provides small replacements built
 * only on top of public GTK 4 API, so the rest of the code keeps its
 * structure.  Menus are implemented as popovers, the toolbar as a GtkBox and
 * accelerators with GtkShortcutController.
 */

#ifndef __IMG_GTK4_COMPAT_H__
#define __IMG_GTK4_COMPAT_H__

#include <gtk/gtk.h>

G_BEGIN_DECLS

#if !GTK_CHECK_VERSION(4, 12, 0)
#error "Photeko needs GTK 4.12 or newer"
#endif

/* ---------------------------------------------------------------------- *
 * Removed enums / constants
 * ---------------------------------------------------------------------- */
typedef enum
{
	GTK_EXPAND = 1 << 0,
	GTK_SHRINK = 1 << 1,
	GTK_FILL   = 1 << 2
}
	GtkAttachOptions;

typedef enum
{
	GTK_SHADOW_NONE,
	GTK_SHADOW_IN,
	GTK_SHADOW_OUT,
	GTK_SHADOW_ETCHED_IN,
	GTK_SHADOW_ETCHED_OUT
}
	GtkShadowType;

#define GTK_WINDOW_TOPLEVEL        0
#define GTK_WIN_POS_CENTER         0
#define GTK_TOOLBAR_ICONS          0
#define GTK_ACCEL_VISIBLE          1
#define GTK_ICON_SIZE_MENU         GTK_ICON_SIZE_NORMAL
#define GTK_ICON_SIZE_BUTTON       GTK_ICON_SIZE_NORMAL
#define GTK_ICON_SIZE_LARGE_TOOLBAR GTK_ICON_SIZE_LARGE
#define GTK_ICON_SIZE_SMALL_TOOLBAR GTK_ICON_SIZE_NORMAL

/* ---------------------------------------------------------------------- *
 * Removed type names (all widgets are plain GtkWidget now)
 * ---------------------------------------------------------------------- */
typedef GtkWidget GtkMenuItem;
typedef GtkWidget GtkCheckMenuItem;
typedef GtkWidget GtkRadioMenuItem;
typedef GtkWidget GtkToolItem;
typedef GtkWidget GtkContainer;

typedef struct _GtkAccelGroup GtkAccelGroup;

#define GTK_CONTAINER(x)        ((GtkWidget *)(x))
#define GTK_MENU_ITEM(x)        ((GtkWidget *)(x))
#define GTK_CHECK_MENU_ITEM(x)  ((GtkWidget *)(x))
#define GTK_RADIO_MENU_ITEM(x)  ((GtkWidget *)(x))
#define GTK_MENU_SHELL(x)       ((GtkWidget *)(x))
#define GTK_TOOL_BUTTON(x)      ((GtkWidget *)(x))
#define GTK_TOOLBAR(x)          ((GtkWidget *)(x))
#define GTK_TABLE(x)            ((GtkWidget *)(x))

/* ---------------------------------------------------------------------- *
 * Application main loop
 * ---------------------------------------------------------------------- */
void     img_compat_init          (void);
void     gtk_main                 (void);
void     gtk_main_quit            (void);
#define  gtk_main_iteration()     g_main_context_iteration( NULL, FALSE )
#define  gtk_events_pending()     g_main_context_pending( NULL )
#define  gdk_threads_add_timeout  g_timeout_add

/* ---------------------------------------------------------------------- *
 * Containers
 * ---------------------------------------------------------------------- */
void gtk_container_add               (GtkWidget *container, GtkWidget *child);
void gtk_container_remove            (GtkWidget *container, GtkWidget *child);
void gtk_container_set_border_width  (GtkWidget *container, guint width);
void gtk_box_pack_start              (GtkBox *box, GtkWidget *child,
									  gboolean expand, gboolean fill, guint padding);
void gtk_box_pack_end                (GtkBox *box, GtkWidget *child,
									  gboolean expand, gboolean fill, guint padding);
void gtk_widget_show_all             (GtkWidget *widget);
#define gtk_widget_set_no_show_all(w, v) g_object_set_data( G_OBJECT(w), "img-no-show-all", GINT_TO_POINTER( (v) ? 1 : 0 ) )
void gtk_widget_destroy              (GtkWidget *widget);
gboolean gtk_widget_hide_on_delete   (GtkWidget *widget);
gint gtk_dialog_run                  (GtkDialog *dialog);

#define gtk_window_new(...)               (gtk_window_new)()
#define gtk_scrolled_window_new(...)      (gtk_scrolled_window_new)()
#define gtk_window_set_position(w, p)     G_STMT_START { (void)(w); } G_STMT_END
#define gtk_window_set_type_hint(w, t)    G_STMT_START { (void)(w); } G_STMT_END
#define gtk_window_add_accel_group(w, g)  img_window_add_accel_group( GTK_WINDOW(w), (g) )
#define gtk_widget_get_toplevel(w)        GTK_WIDGET( gtk_widget_get_root( (w) ) )
#define gtk_paned_add1(p, c)              gtk_paned_set_start_child( GTK_PANED(p), (c) )
#define gtk_paned_add2(p, c)              gtk_paned_set_end_child( GTK_PANED(p), (c) )

void gtk_window_get_size             (GtkWindow *window, gint *width, gint *height);

/* GtkTable -> GtkGrid */
GtkWidget *gtk_table_new             (guint rows, guint columns, gboolean homogeneous);
void       gtk_table_attach          (GtkWidget *table, GtkWidget *child,
									  guint left, guint right, guint top, guint bottom,
									  GtkAttachOptions xoptions, GtkAttachOptions yoptions,
									  guint xpadding, guint ypadding);
void       gtk_table_set_row_spacings(GtkWidget *table, guint spacing);
void       gtk_table_set_col_spacings(GtkWidget *table, guint spacing);

/* Shadow types are gone: use frames where meaningful, ignore otherwise */
void gtk_frame_set_shadow_type            (GtkFrame *frame, GtkShadowType type);
void gtk_viewport_set_shadow_type         (GtkViewport *viewport, GtkShadowType type);
void gtk_scrolled_window_set_shadow_type  (GtkScrolledWindow *sw, GtkShadowType type);

/* ---------------------------------------------------------------------- *
 * Editable / entries / buttons
 * ---------------------------------------------------------------------- */
/* GtkSpinButton is not a GtkEntry any more: treat all of them as editables. */
void img_entry_set_max_length (GtkWidget *entry, gint max);
#define gtk_entry_set_max_length(e, n)    img_entry_set_max_length( GTK_WIDGET(e), (n) )
#define gtk_entry_set_text(e, t)          gtk_editable_set_text( GTK_EDITABLE(e), (t) )
#define gtk_entry_get_text(e)             gtk_editable_get_text( GTK_EDITABLE(e) )
#define gtk_entry_set_width_chars(e, n)   gtk_editable_set_width_chars( GTK_EDITABLE(e), (n) )
#define gtk_button_set_image(b, i)        gtk_button_set_child( GTK_BUTTON(b), (i) )
#define gtk_button_set_always_show_image(b, v) G_STMT_START { (void)(b); } G_STMT_END

/* gtk_image_new_from_icon_name() lost its size argument */
GtkWidget *img_image_new_from_icon_name (const gchar *name);
#define gtk_image_new_from_icon_name(name, ...) img_image_new_from_icon_name( (name) )

/* ---------------------------------------------------------------------- *
 * Icon theme
 * ---------------------------------------------------------------------- */
#define gtk_icon_theme_get_default()  gtk_icon_theme_get_for_display( gdk_display_get_default() )
GdkPixbuf *img_icon_theme_load_icon  (GtkIconTheme *theme, const gchar *name, gint size);
#define gtk_icon_theme_load_icon(t, n, s, f, e) img_icon_theme_load_icon( (t), (n), (s) )

/* ---------------------------------------------------------------------- *
 * Colours / fonts
 * ---------------------------------------------------------------------- */
#define gtk_font_button_get_font_name(b)    gtk_font_chooser_get_font( GTK_FONT_CHOOSER(b) )
#define gtk_font_button_set_font_name(b, f) gtk_font_chooser_set_font( GTK_FONT_CHOOSER(b), (f) )

/* ---------------------------------------------------------------------- *
 * File chooser
 * ---------------------------------------------------------------------- */
gchar  *gtk_file_chooser_get_filename  (GtkFileChooser *chooser);
GSList *gtk_file_chooser_get_filenames (GtkFileChooser *chooser);
#define gtk_file_chooser_set_do_overwrite_confirmation(c, v) \
		G_STMT_START { (void)(c); } G_STMT_END

/* ---------------------------------------------------------------------- *
 * Accelerators
 * ---------------------------------------------------------------------- */
GtkAccelGroup *gtk_accel_group_new       (void);
void           img_window_add_accel_group(GtkWindow *window, GtkAccelGroup *group);
void           gtk_widget_add_accelerator(GtkWidget *widget, const gchar *signal,
										  GtkAccelGroup *group, guint key,
										  GdkModifierType mods, guint flags);
gboolean       gtk_widget_remove_accelerator(GtkWidget *widget, GtkAccelGroup *group,
											 guint key, GdkModifierType mods);

/* ---------------------------------------------------------------------- *
 * Menus (popover based)
 * ---------------------------------------------------------------------- */
GtkWidget *gtk_menu_bar_new                 (void);
GtkWidget *gtk_menu_new                     (void);
GtkWidget *gtk_menu_item_new_with_mnemonic  (const gchar *label);
GtkWidget *gtk_separator_menu_item_new      (void);
void       gtk_menu_item_set_submenu        (GtkWidget *item, GtkWidget *menu);
void       gtk_menu_shell_append            (GtkWidget *shell, GtkWidget *child);

GtkWidget *gtk_check_menu_item_new_with_label (const gchar *label);
void       gtk_check_menu_item_set_active   (GtkWidget *item, gboolean active);
gboolean   gtk_check_menu_item_get_active   (GtkWidget *item);

GtkWidget *gtk_radio_menu_item_new_with_label            (GSList *group, const gchar *label);
GtkWidget *gtk_radio_menu_item_new_with_label_from_widget(GtkWidget *member, const gchar *label);
GSList    *gtk_radio_menu_item_get_group                 (GtkWidget *item);

/* ---------------------------------------------------------------------- *
 * Toolbar (GtkBox based)
 * ---------------------------------------------------------------------- */
GtkWidget *gtk_toolbar_new                  (void);
void       gtk_toolbar_insert               (GtkWidget *toolbar, GtkWidget *item, gint pos);
#define    gtk_toolbar_set_style(t, s)      G_STMT_START { (void)(t); } G_STMT_END
GtkWidget *gtk_tool_button_new              (GtkWidget *icon_widget, const gchar *label);
void       gtk_tool_button_set_icon_widget  (GtkWidget *button, GtkWidget *icon);
GtkWidget *gtk_tool_item_new                (void);
GtkWidget *gtk_separator_tool_item_new      (void);


/* ---------------------------------------------------------------------- *
 * Toggle / check / radio buttons
 *
 * GtkCheckButton is no longer a GtkToggleButton, but the code treats both
 * alike, so these helpers dispatch on the real type.
 * ---------------------------------------------------------------------- */
gboolean   img_toggle_get_active  (GtkWidget *widget);
void       img_toggle_set_active  (GtkWidget *widget, gboolean active);

#undef  GTK_TOGGLE_BUTTON
#define GTK_TOGGLE_BUTTON(x)               ((GtkWidget *)(x))
#define gtk_toggle_button_get_active(w)    img_toggle_get_active( GTK_WIDGET(w) )
#define gtk_toggle_button_set_active(w, v) img_toggle_set_active( GTK_WIDGET(w), (v) )

#define GTK_RADIO_BUTTON(x)                ((GtkWidget *)(x))
GtkWidget *gtk_radio_button_new_with_mnemonic             (GSList *group, const gchar *label);
GtkWidget *gtk_radio_button_new_with_mnemonic_from_widget (GtkWidget *member, const gchar *label);

/* ---------------------------------------------------------------------- *
 * GdkColor (removed) on top of GdkRGBA
 * ---------------------------------------------------------------------- */
typedef struct
{
	guint32 pixel;
	guint16 red;
	guint16 green;
	guint16 blue;
}
	GdkColor;

GtkWidget *gtk_color_button_new_with_color (const GdkColor *color);
void       gtk_color_button_set_color      (GtkColorButton *button, const GdkColor *color);
void       gtk_color_button_get_color      (GtkColorButton *button, GdkColor *color);
void       gtk_color_button_set_alpha      (GtkColorButton *button, guint16 alpha);
guint16    gtk_color_button_get_alpha      (GtkColorButton *button);
gchar     *gdk_color_to_string             (const GdkColor *color);
#define    gtk_color_button_set_use_alpha(b, v) \
		   gtk_color_chooser_set_use_alpha( GTK_COLOR_CHOOSER(b), (v) )

/* ---------------------------------------------------------------------- *
 * File chooser path based helpers (GTK 4 uses GFile)
 * ---------------------------------------------------------------------- */
gboolean img_file_chooser_set_folder   (GtkFileChooser *chooser, const gchar *path);
gchar   *img_file_chooser_get_folder   (GtkFileChooser *chooser);
gboolean img_file_chooser_set_filename (GtkFileChooser *chooser, const gchar *path);
#define gtk_file_chooser_set_current_folder(c, p) img_file_chooser_set_folder( (c), (p) )
#define gtk_file_chooser_get_current_folder(c)    img_file_chooser_get_folder( (c) )
#define gtk_file_chooser_set_filename(c, p)       img_file_chooser_set_filename( (c), (p) )

/* ---------------------------------------------------------------------- *
 * Rich text serialisation (removed from GTK 4)
 *
 * Reads and writes the GTK 3 "GTKTEXTBUFFERCONTENTS-0001" format so that
 * existing project files keep working.
 * ---------------------------------------------------------------------- */
guint8  *img_text_buffer_serialize   (GtkTextBuffer *buffer, gsize *length);
gboolean img_text_buffer_deserialize (GtkTextBuffer *buffer, const guint8 *data,
									  gsize length);

G_END_DECLS

#endif /* __IMG_GTK4_COMPAT_H__ */
