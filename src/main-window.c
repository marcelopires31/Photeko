/*
 *  Copyright (c) 2009-2019 Giuseppe Torelli <colossus73@gmail.com>
 *  Copyright (c) 2009 Tadej Borovšak 	<tadeboro@gmail.com>
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License,or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU Library General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not,write to the Free Software
 *  Foundation,Inc.,59 Temple Place - Suite 330,Boston,MA 02111-1307,USA.
 *
 */

#ifdef HAVE_CONFIG_H
#  include <config.h>
#endif
#include <assert.h>

#include "main-window.h"
#include "media.h"
#include "effectpacks.h"
#include "canvas.h"
#include "musicmix.h"
#include "logos.h"
#include "transition-picker.h"
#include "callbacks.h"
#include "export.h"
#include "subtitles.h"
#include "imgcellrendererpixbuf.h"
#include "video_formats.h"
#include "template.h"
#include "video.h"
#include "brand.h"
#include "festive.h"
#include "undo.h"
#include "motion.h"
#include "timeline.h"
#include "blur.h"
#include "snapshot.h"
#include "category.h"

/* ****************************************************************************
 * Local function declarations
 * ************************************************************************* */
static void img_random_button_clicked(GtkButton *, img_window_struct *);
static void img_apply_transition_to_all(GtkButton *, img_window_struct *);
static void img_speed_chip_toggled(GtkToggleButton *, img_window_struct *);
static void img_speed_combo_sync(GtkComboBox *, gpointer);
static GtkWidget *speed_chips[3];
static gboolean   speed_syncing = FALSE;
static GdkPixbuf *img_set_random_transition(img_window_struct *, slide_struct *);
static void img_combo_box_speed_changed (GtkComboBox *,  img_window_struct *);
static void img_trans_secs_changed (GtkSpinButton *, img_window_struct *);
static void img_apply_trans_speed (img_window_struct *, gdouble);
static gint img_speed_preset_index (gdouble);

static void img_image_area_hover (img_window_struct *img, gdouble x, gdouble y)
{
	img_canvas_hover (img, x, y);
}

/* Player bar under the preview */
static void img_preview_bar_play (GtkButton *b, img_window_struct *img)
{
	(void) b;
	if (img->slides_nr == 0)
		return;
	img_start_stop_preview (img->fullscreen_music_preview, img);
}

static void img_preview_bar_seek (img_window_struct *img, gdouble dt, gboolean absolute)
{
	gdouble t = img_timeline_now ();

	if (img->slides_nr == 0 || img->export_is_running)
		return;
	if (t < 0)
		t = 0;
	t = absolute ? dt : MAX (0, t + dt);
	if (img->preview_is_running)
	{
		/* stop, move, and keep playing from the new place */
		img_start_stop_preview (img->fullscreen_music_preview, img);
		img_timeline_park (t);
		img_start_stop_preview (img->fullscreen_music_preview, img);
	}
	else if (absolute)
		img_timeline_park (t);
	else
		img_timeline_nudge (dt);
}

static void img_preview_bar_rewind (GtkButton *b, img_window_struct *img) { (void) b; img_preview_bar_seek (img, 0, TRUE); }
static void img_preview_bar_back (GtkButton *b, img_window_struct *img) { (void) b; img_preview_bar_seek (img, -5, FALSE); }
static void img_preview_bar_fwd (GtkButton *b, img_window_struct *img) { (void) b; img_preview_bar_seek (img, 5, FALSE); }
static void img_slide_cut(GtkMenuItem * , img_window_struct *);
static void img_slide_copy(GtkMenuItem * , img_window_struct *);
static void img_slide_paste(GtkMenuItem* , img_window_struct *);
static void img_report_slides_transitions(img_window_struct *);
static void img_clear_audio_files(GtkButton *, img_window_struct *);
static gboolean img_on_drop_audio (GtkDropTarget *, const GValue *, gdouble, gdouble, img_window_struct *);
static void img_sub_textview_focus_in (GtkEventControllerFocus *, img_window_struct *);
static void img_sub_textview_focus_out(GtkEventControllerFocus *, img_window_struct *);
static void img_activate_remove_button_music_liststore(GtkTreeModel *, GtkTreePath *, GtkTreeIter *, img_window_struct *);
static void img_quit_menu(GtkMenuItem *, img_window_struct *);
static void img_select_all_thumbnails(GtkMenuItem *, img_window_struct *);
static void img_unselect_all_thumbnails(GtkMenuItem *, img_window_struct *);
static void img_goto_line_entry_activate(GtkWidget *, img_window_struct *);
static gint img_sort_none_before_other(GtkTreeModel *, GtkTreeIter *, GtkTreeIter *, gpointer);
static void img_check_numeric_entry (GtkEditable *entry, gchar *text, gint lenght, gint *position, gpointer data);
static void img_show_uri(GtkMenuItem *, img_window_struct *);
static void img_show_shortcuts( GtkWidget *item, img_window_struct *img );
static void img_select_slide_from_slide_report_dialog(GtkButton *, img_window_struct *);
static void img_show_slides_report_dialog(GtkMenuItem *, img_window_struct *);

static void
img_iconview_selection_button_press( GtkGestureClick  *gesture,
									 gint              n_press,
									 gdouble           x,
									 gdouble           y,
									 img_window_struct *img );

static gboolean
img_scroll_thumb( GtkEventControllerScroll *controller,
				  gdouble                   dx,
				  gdouble                   dy,
				  img_window_struct        *img );

static gboolean
img_subtitle_update( img_window_struct *img );

static GtkWidget *
img_create_subtitle_animation_combo( void );

static void
img_toggle_mode( GtkCheckMenuItem  *item,
				 img_window_struct *img );

static gint
img_sort_report_transitions( gconstpointer a,
							 gconstpointer b );

static void
img_toggle_frame_rate( GtkCheckMenuItem  *item,
					   img_window_struct *img );

static GtkWidget *
img_load_icon_from_theme(GtkIconTheme *icon_theme, gchar *name, gint size);

/* ****************************************************************************
 * Function definitions
 * ************************************************************************* */

/* Collapsible section of the side panel (replaces the old framed groups) */
static GtkWidget *img_section_new(void)
{
	GtkWidget *section = gtk_expander_new(NULL);

	gtk_expander_set_expanded(GTK_EXPANDER(section), TRUE);
	gtk_widget_add_css_class(section, "img-section");
	return section;
}

/* A section that is always open: the title stays, the arrow goes away */
static void img_section_keep_open_cb(GObject *obj, GParamSpec *pspec, gpointer d)
{
	(void)pspec; (void)d;
	if( ! gtk_expander_get_expanded( GTK_EXPANDER( obj ) ) )
		gtk_expander_set_expanded( GTK_EXPANDER( obj ), TRUE );
}

static void img_section_lock(GtkWidget *section)
{
	gtk_expander_set_expanded(GTK_EXPANDER(section), TRUE);
	gtk_widget_add_css_class(section, "locked");
	{
		GtkWidget *title = gtk_widget_get_first_child(section);
		GtkWidget *arrow = title ? gtk_widget_get_first_child(title) : NULL;
		if (arrow && !g_strcmp0(gtk_widget_get_css_name(arrow), "arrow"))
			gtk_widget_set_visible(arrow, FALSE);
	}
	g_signal_connect(section, "notify::expanded", G_CALLBACK(img_section_keep_open_cb), NULL);
}

static const gchar *img_section_title(GtkWidget *section)
{
	GtkWidget *l = gtk_expander_get_label_widget(GTK_EXPANDER(section));
	return GTK_IS_LABEL(l) ? gtk_label_get_text(GTK_LABEL(l)) : "";
}

/* Is the (already translated, markup-free) section title the one marked in 'marked'? */
static gboolean img_title_is(const gchar *t, const gchar *marked)
{
	gchar *plain = g_strdup(marked);
	gboolean same;

	str_replace(plain, "<b>", "");
	str_replace(plain, "</b>", "");
	same = !g_strcmp0(t, plain);
	g_free(plain);
	return same;
}

/* Button for the header bar: icon followed by a short label */
static GtkWidget *img_header_button_new(const gchar *icon_name, const gchar *label)
{
	GtkWidget *button = gtk_button_new();
	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);

	gtk_box_append(GTK_BOX(box), img_image_new_from_icon_name(icon_name));
	gtk_box_append(GTK_BOX(box), gtk_label_new(label));
	gtk_button_set_child(GTK_BUTTON(button), box);
	return button;
}

/* ---- floating header bar + toolbar (Ubuntu video player style) ---------- */
static GtkWidget *float_revealer = NULL;
static guint      float_timer = 0;
static gboolean   float_over_preview = FALSE;

static gboolean
img_float_hide_cb (gpointer data)
{
	(void)data;
	float_timer = 0;
	if (float_over_preview && float_revealer)
		gtk_revealer_set_reveal_child (GTK_REVEALER (float_revealer), FALSE);
	return G_SOURCE_REMOVE;
}

static void
img_float_motion_cb (GtkEventControllerMotion *c, gdouble x, gdouble y, gpointer data)
{
	(void)c; (void)x; (void)y; (void)data;
	if (! float_revealer)
		return;
	if (! gtk_revealer_get_reveal_child (GTK_REVEALER (float_revealer)))
		gtk_revealer_set_reveal_child (GTK_REVEALER (float_revealer), TRUE);
	if (float_timer)
		g_source_remove (float_timer);
	float_timer = g_timeout_add (3000, img_float_hide_cb, NULL);
}

static void
img_float_enter_cb (GtkEventControllerMotion *c, gdouble x, gdouble y, gpointer data)
{
	(void)c; (void)x; (void)y; (void)data;
	float_over_preview = TRUE;
	if (! float_timer)
		float_timer = g_timeout_add (3000, img_float_hide_cb, NULL);
}

static void
img_float_leave_cb (GtkEventControllerMotion *c, gpointer data)
{
	(void)c; (void)data;
	float_over_preview = FALSE;
}

/* The side panel keeps clear of the floating bars while they are shown */
static void
img_float_revealed_cb (GObject *obj, GParamSpec *pspec, gpointer data)
{
	img_window_struct *img = data;
	gboolean shown = gtk_revealer_get_reveal_child (GTK_REVEALER (obj));
	(void)pspec;
	(void)shown;
}

static const gchar *float_css =
	".preview-stage, .preview-stage scrolledwindow { background: #171a21; }"
	".preview-bar { background: #171a21; padding: 2px 8px 4px 8px; }"
	".preview-bar label { color: #c9ced8; font-family: monospace; font-size: 10.5pt; }"
	".preview-bar button { color: #e6e9ef; min-height: 24px; min-width: 28px; padding: 0 6px; }"
	".nobar { min-height: 0; padding: 0; margin: 0; border: none; background: none; box-shadow: none; }"
	".floating-bars { background: #1f232b; border: none; border-radius: 0; box-shadow: none; padding: 4px 12px 6px 12px; }"
	".floating-bars headerbar { background: transparent; box-shadow: none; border: none; min-height: 46px; }"
	".floating-bars toolbar, .floating-bars .toolbar { background: transparent; }"
	".floating-bars label, .floating-bars image { color: #ffffff; }"
	".floating-bars button:not(.suggested-action) { color: #ffffff; background: transparent; box-shadow: none; }"
	".floating-bars button:not(.suggested-action):hover { background: rgba(255,255,255,0.16); }"
	".floating-bars button { border-radius: 18px; }"
	/* menus open from inside the bars: dark, like the bars */
	".floating-bars popover > contents { background: #2b2f38; color: #ffffff; }"
	".floating-bars popover .img-menuitem:hover { background: rgba(255,255,255,0.14); }"
	".floating-bars popover separator { background: rgba(255,255,255,0.18); }";

static void
img_float_bars_setup (img_window_struct *img, GtkWidget *header_bar)
{
	GtkWidget *overlay = g_object_get_data (G_OBJECT (img->photeko_window), "photeko-overlay");
	GtkWidget *bars = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
	GtkWidget *revealer = gtk_revealer_new ();
	GtkCssProvider *prov = gtk_css_provider_new ();
	GtkEventController *motion = gtk_event_controller_motion_new ();
	GtkEventController *pm = gtk_event_controller_motion_new ();

	gtk_css_provider_load_from_data (prov, float_css, -1);
	gtk_style_context_add_provider_for_display (gdk_display_get_default (), GTK_STYLE_PROVIDER (prov),
												GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	g_object_unref (prov);

	gtk_widget_add_css_class (bars, "floating-bars");
	gtk_box_pack_start (GTK_BOX (bars), header_bar, FALSE, FALSE, 0);
	gtk_box_pack_start (GTK_BOX (bars), img->toolbar, FALSE, FALSE, 0);

	gtk_revealer_set_transition_type (GTK_REVEALER (revealer), GTK_REVEALER_TRANSITION_TYPE_SLIDE_DOWN);
	gtk_revealer_set_transition_duration (GTK_REVEALER (revealer), 220);
	gtk_revealer_set_child (GTK_REVEALER (revealer), bars);
	gtk_revealer_set_reveal_child (GTK_REVEALER (revealer), TRUE);
	gtk_widget_set_valign (revealer, GTK_ALIGN_START);
	gtk_widget_set_halign (revealer, GTK_ALIGN_FILL);
	/* The bars sit above the editor and never cover the picture */
	gtk_box_prepend (GTK_BOX (gtk_overlay_get_child (GTK_OVERLAY (overlay))), revealer);
	float_revealer = revealer;
	g_signal_connect (revealer, "notify::reveal-child", G_CALLBACK (img_float_revealed_cb), img);

	(void)motion; (void)pm;
}

void
img_bars_set_visible (gboolean on)
{
	if (float_revealer)
		gtk_widget_set_visible (float_revealer, on);
}

img_window_struct *img_create_window (void)
{
	img_window_struct *img_struct = NULL;
	GtkWidget *vbox1;
	GtkWidget *header_bar, *menu_button, *main_menu_popover, *export_button;
	GtkWidget *menuitem1;
	GtkWidget *menuitem2;
	GtkWidget *menu1;
	GtkWidget *imagemenuitem1;
	GtkWidget *imagemenuitem5;
	GtkWidget *separatormenuitem1;
	GtkWidget *slide_menu;
	GtkWidget *deselect_all_menu;
	GtkWidget *menuitem3;
	GtkWidget *tmp_image;
	GtkWidget *menu3;
	GtkWidget *about;
	GtkWidget *contents;
	GtkToolItem *new_button;
	GtkWidget *add_slide;
	GtkWidget *separatortoolitem;
	GtkWidget *toolbutton_slide_goto, *label_of;
	GtkToolItem *first_slide, *last_slide, *prev_slide, *next_slide;
	GtkWidget *video_tab;
	GtkWidget *audio_tab;
	GtkWidget *swindow, *scrollable_window;
	GtkWidget *viewport;
	GtkWidget *align;
	GtkWidget *vbox_frames, *vbox_audio_frames;
	GtkWidget *frame1, *frame2, *frame3, *frame4, *frame_label;
	GtkWidget *transition_label;
	GtkWidget *vbox_info_slide, *vbox_slide_motion, *vbox_slide_caption, *vbox_slide_position;
	GtkWidget *table;
	GtkWidget *duration_label;
	GtkWidget *trans_duration_label;
	GtkWidget *total_time;
	GtkWidget *hbox_stop_points, *stop_points_label;
	GtkWidget *hbox_time_offset, *time_offset_label;
	GtkWidget *hbox_textview, *text_animation_hbox;
	GtkWidget *hbox_music_label;
	GtkWidget *hbox_fadeout;
	GtkWidget *fadeout_duration;
	GtkWidget *music_time;
	GtkWidget *hbox_buttons, *move_up_button;
	GtkWidget *move_down_button, *clear_button, *image_buttons, *vbox2, *scrolledwindow1;
    GtkWidget *message_scroll, *message_view;
	GtkCellRenderer *renderer, *pixbuf_cell;
	//GtkTreeSelection *selection;
	GtkTreeViewColumn *column;
	GtkIconTheme *icon_theme;
	GdkPixbuf *icon;
	gint x;
	GtkWidget *eventbox;
	GtkWidget *a_label;
	GtkWidget *a_hbox;
	GtkWidget *modes_vbox;
	GtkWidget *vpaned;
	GtkWidget *properties_menu;
	GtkWidget *preview_menu;
	GtkWidget *import_menu;
	GtkWidget *import_audio_menu;
	GtkWidget *import_button;
	GtkWidget *import_audio_button;
	GtkToolItem *remove_button;
	GtkWidget *flip_button;
	GtkToolItem *zoom_in_button, *zoom_out_button, *zoom_normal, *zoom_fit;
	GtkWidget *export_menu;
	GdkPixbuf *pixbuf;
	GtkWidget *flip_horizontally_menu;
	GtkWidget *rotate_left_menu;
	GtkWidget *rotate_right_menu;
	GtkWidget *rotate_left_button;
	GtkWidget *rotate_right_button;
	GtkWidget *tmp_checks[PREVIEW_FPS_NO_PRESETS];

	img_struct = g_new0(img_window_struct, 1);

	/* Set some default values */
	img_struct->background_color[0] = 0;
	img_struct->background_color[1] = 0;
	img_struct->background_color[2] = 0;
	img_struct->slides_nr = 0;
	img_struct->distort_images = TRUE;

	img_struct->maxoffx = 0;
	img_struct->maxoffy = 0;
	img_struct->current_point.offx = 0;
	img_struct->current_point.offy = 0;
	img_struct->current_point.zoom = 1;

	img_struct->video_size[0] = 1920;
	img_struct->video_size[1] = 1080;
	img_struct->video_ratio = (gdouble)1920 / 1080;
	img_struct->video_format_index = 0; /* MP4 H.264 + AAC is default */
    img_struct->aspect_ratio_index = 0;
    img_struct->bitrate_index = 1;   /* balanced quality */
    img_struct->fps_index = 2;       /* 30 fps */
	img_struct->normalize_audio = TRUE;
	img_struct->blur_background = TRUE;
	img_set_blur_background( TRUE );
    img_struct->export_fps = video_format_list[img_struct->video_format_index].fps_list[img_struct->fps_index].numerator;
    img_struct->export_fps /= video_format_list[img_struct->video_format_index].fps_list[img_struct->fps_index].denominator;

    img_struct->audio_fadeout = 5;

	img_struct->final_transition.duration = 0;
	img_struct->final_transition.render = NULL;
	img_struct->final_transition.speed = NORMAL;


	/* GUI STUFF */
	icon_theme = gtk_icon_theme_get_default();
	icon = gtk_icon_theme_load_icon(icon_theme, "photeko", 24, 0, NULL);

	img_struct->photeko_window = gtk_window_new (GTK_WINDOW_TOPLEVEL);
	gtk_window_set_icon_name (GTK_WINDOW(img_struct->photeko_window),"photeko");
	gtk_window_set_default_size (GTK_WINDOW(img_struct->photeko_window), 1280, 780);
	gtk_window_set_position (GTK_WINDOW(img_struct->photeko_window),GTK_WIN_POS_CENTER);
	img_refresh_window_title(img_struct);
	g_signal_connect (G_OBJECT (img_struct->photeko_window),"close-request",G_CALLBACK (img_quit_application),img_struct);
	g_signal_connect (G_OBJECT (img_struct->photeko_window), "destroy", G_CALLBACK (gtk_main_quit), NULL );
	{
		/* Window wide keys (fullscreen handling); capture phase so that they
		 * are seen before the focused widget gets them. */
		GtkEventController *key = gtk_event_controller_key_new();

		gtk_event_controller_set_propagation_phase(key, GTK_PHASE_CAPTURE);
		g_signal_connect (key, "key-pressed", G_CALLBACK(img_key_pressed), img_struct);
		gtk_widget_add_controller(img_struct->photeko_window, key);
	}
	img_struct->accel_group = gtk_accel_group_new();

	vbox1 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_widget_show (vbox1);
	/* The header bar and the toolbar float over the preview (like the Ubuntu
	 * video player): an overlay holds the editor, a revealer holds the bars. */
	{
		GtkWidget *overlay = gtk_overlay_new ();
		gtk_overlay_set_child (GTK_OVERLAY (overlay), vbox1);
		gtk_window_set_child (GTK_WINDOW (img_struct->photeko_window), overlay);
		g_object_set_data (G_OBJECT (img_struct->photeko_window), "photeko-overlay", overlay);
	}

	/* Header bar: the main actions live here, together with one application
	 * menu (the old menu bar entries become sub menus of the hamburger menu) */
	header_bar = gtk_header_bar_new ();
	/* Empty titlebar: keeps the window's resize edges, the real bar floats */
	{
		GtkWidget *nobar = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
		gtk_widget_set_size_request (nobar, -1, 1);
		gtk_widget_add_css_class (nobar, "nobar");
		gtk_window_set_titlebar (GTK_WINDOW (img_struct->photeko_window), nobar);
	}

	/* Create the menu items (a vertical list shown in a popover) */
	img_struct->menubar = gtk_menu_new ();

	menuitem1 = gtk_menu_item_new_with_mnemonic (_("_Slideshow"));
	gtk_container_add (GTK_CONTAINER (img_struct->menubar), menuitem1);

	menu1 = gtk_menu_new ();
	gtk_menu_item_set_submenu (GTK_MENU_ITEM (menuitem1), menu1);

	imagemenuitem1 = gtk_menu_item_new_with_mnemonic(_("_New"));
	gtk_container_add (GTK_CONTAINER (menu1), imagemenuitem1);
	gtk_widget_add_accelerator (imagemenuitem1,"activate", img_struct->accel_group,GDK_KEY_n,GDK_CONTROL_MASK,GTK_ACCEL_VISIBLE);
	g_signal_connect (G_OBJECT (imagemenuitem1),"activate",G_CALLBACK (img_new_slideshow),img_struct);

	img_struct->open_menu = gtk_menu_item_new_with_mnemonic (_("_Open"));
	gtk_container_add (GTK_CONTAINER (menu1), img_struct->open_menu);
	gtk_widget_add_accelerator (img_struct->open_menu,"activate", img_struct->accel_group,GDK_KEY_o,GDK_CONTROL_MASK,GTK_ACCEL_VISIBLE);
	g_signal_connect (G_OBJECT (img_struct->open_menu),"activate",G_CALLBACK (img_choose_slideshow_filename),img_struct);

    img_struct->import_project_menu = gtk_menu_item_new_with_mnemonic (_("Import slideshow"));
    gtk_container_add (GTK_CONTAINER (menu1),img_struct->import_project_menu);
    g_signal_connect (G_OBJECT (img_struct->import_project_menu),"activate",G_CALLBACK (img_choose_slideshow_filename),img_struct);

	img_struct->save_menu = gtk_menu_item_new_with_mnemonic (_("_Save"));
	gtk_container_add (GTK_CONTAINER (menu1), img_struct->save_menu);
	gtk_widget_add_accelerator (img_struct->save_menu,"activate", img_struct->accel_group,GDK_KEY_s,GDK_CONTROL_MASK,GTK_ACCEL_VISIBLE);
	g_signal_connect (G_OBJECT (img_struct->save_menu),"activate",G_CALLBACK (img_choose_slideshow_filename),img_struct);

	img_struct->save_as_menu = gtk_menu_item_new_with_mnemonic (_("Save _As"));
	gtk_container_add (GTK_CONTAINER (menu1), img_struct->save_as_menu);
	g_signal_connect (G_OBJECT (img_struct->save_as_menu),"activate",G_CALLBACK (img_choose_slideshow_filename),img_struct);

	img_struct->close_menu = gtk_menu_item_new_with_mnemonic (_("_Close"));
	gtk_container_add (GTK_CONTAINER (menu1), img_struct->close_menu);
	gtk_widget_add_accelerator (img_struct->close_menu,"activate", img_struct->accel_group,GDK_KEY_w,GDK_CONTROL_MASK,GTK_ACCEL_VISIBLE);
	g_signal_connect (G_OBJECT (img_struct->close_menu),"activate",G_CALLBACK (img_close_slideshow),img_struct);

	separatormenuitem1 = gtk_separator_menu_item_new ();
	gtk_container_add (GTK_CONTAINER (menu1), separatormenuitem1);

	import_menu = gtk_menu_item_new_with_mnemonic (_("Import p_ictures"));
	gtk_container_add (GTK_CONTAINER (menu1),import_menu);
	gtk_widget_add_accelerator (import_menu,"activate",img_struct->accel_group,GDK_KEY_i,GDK_CONTROL_MASK,GTK_ACCEL_VISIBLE);
	g_signal_connect (G_OBJECT (import_menu),"activate",G_CALLBACK (img_add_slides_thumbnails),img_struct);
	
	{
		GtkWidget *import_video_menu = gtk_menu_item_new_with_mnemonic (_("Import _video clips"));
		gtk_container_add (GTK_CONTAINER (menu1), import_video_menu);
		g_signal_connect (G_OBJECT (import_video_menu),"activate",G_CALLBACK (img_video_import),img_struct);
	}

	import_audio_menu = gtk_menu_item_new_with_mnemonic (_("Import _music"));
	gtk_container_add (GTK_CONTAINER (menu1),import_audio_menu);
	gtk_widget_add_accelerator (import_audio_menu,"activate",img_struct->accel_group,GDK_KEY_m,GDK_CONTROL_MASK,GTK_ACCEL_VISIBLE);
	g_signal_connect (G_OBJECT (import_audio_menu),"activate",G_CALLBACK (img_select_audio_files_to_add),img_struct);

	properties_menu = gtk_menu_item_new_with_mnemonic (_("_Properties"));
	gtk_container_add (GTK_CONTAINER (menu1), properties_menu);
	gtk_widget_add_accelerator (properties_menu,"activate",img_struct->accel_group,GDK_KEY_p,GDK_CONTROL_MASK,GTK_ACCEL_VISIBLE);
	g_signal_connect (G_OBJECT (properties_menu), "activate", G_CALLBACK (img_project_properties), img_struct);
	{
		GtkWidget *brand_menu = gtk_menu_item_new_with_mnemonic (_("_Brand kit (logo, colour, font)..."));
		gtk_container_add (GTK_CONTAINER (menu1), brand_menu);
		g_signal_connect (G_OBJECT (brand_menu), "activate", G_CALLBACK (img_brand_dialog), img_struct);
	}
	{
		GtkWidget *packs_menu = gtk_menu_item_new_with_mnemonic (_("Effect _packs..."));
		gtk_container_add (GTK_CONTAINER (menu1), packs_menu);
		g_signal_connect (G_OBJECT (packs_menu), "activate", G_CALLBACK (img_effect_packs_dialog), img_struct);
	}

	separatormenuitem1 = gtk_separator_menu_item_new ();
	gtk_container_add (GTK_CONTAINER (menu1), separatormenuitem1);

	preview_menu = gtk_menu_item_new_with_mnemonic (_("Preview"));
	gtk_menu_shell_append( GTK_MENU_SHELL( menu1 ), preview_menu);
	
	menu3 = gtk_menu_new ();
	gtk_menu_item_set_submenu (GTK_MENU_ITEM (preview_menu), menu3);

	img_struct->fullscreen_music_preview = gtk_menu_item_new_with_mnemonic(_("With music") );
	g_signal_connect (G_OBJECT (img_struct->fullscreen_music_preview),"activate",G_CALLBACK (img_start_stop_preview),img_struct);
	gtk_menu_shell_append( GTK_MENU_SHELL( menu3 ), img_struct->fullscreen_music_preview );
	
	img_struct->fullscreen_no_music = gtk_menu_item_new_with_mnemonic(_("Without music") );
	gtk_widget_add_accelerator (img_struct->fullscreen_no_music, "activate",img_struct->accel_group, GDK_KEY_m, GDK_SHIFT_MASK|GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE);
	g_signal_connect (G_OBJECT (img_struct->fullscreen_no_music),"activate",G_CALLBACK (img_start_stop_preview), img_struct);
	gtk_menu_shell_append( GTK_MENU_SHELL( menu3 ), img_struct->fullscreen_no_music );
	
	img_struct->fullscreen_loop_preview = gtk_menu_item_new_with_mnemonic(_("Continuos") );
	gtk_widget_add_accelerator (img_struct->fullscreen_loop_preview, "activate",img_struct->accel_group,GDK_KEY_p,GDK_SHIFT_MASK|GDK_CONTROL_MASK,GTK_ACCEL_VISIBLE);
	g_signal_connect (G_OBJECT (img_struct->fullscreen_loop_preview),"activate",G_CALLBACK (img_start_stop_preview), img_struct);
	gtk_menu_shell_append( GTK_MENU_SHELL( menu3 ), img_struct->fullscreen_loop_preview );

	export_menu = gtk_menu_item_new_with_mnemonic (_("Ex_port"));
	gtk_container_add (GTK_CONTAINER (menu1), export_menu);
	gtk_widget_add_accelerator (export_menu, "activate",img_struct->accel_group,GDK_KEY_Return,GDK_CONTROL_MASK,GTK_ACCEL_VISIBLE);
	g_signal_connect (G_OBJECT (export_menu),"activate",G_CALLBACK (img_exporter),img_struct);

	{
		GtkWidget *gif_menu = gtk_menu_item_new_with_mnemonic (_("Export animated _GIF..."));
		gtk_container_add (GTK_CONTAINER (menu1), gif_menu);
		gtk_widget_set_tooltip_text (gif_menu, _("A short animated picture, without sound, for chats and web pages"));
		g_signal_connect (G_OBJECT (gif_menu),"activate",G_CALLBACK (img_export_gif),img_struct);
	}
	{
		GtkWidget *cover_menu = gtk_menu_item_new_with_mnemonic (_("Save the _cover (marked frame)..."));
		gtk_container_add (GTK_CONTAINER (menu1), cover_menu);
		gtk_widget_set_tooltip_text (cover_menu, _("Saves the frame at the time marked on the timeline, with titles and logos, as the video's cover or thumbnail"));
		g_signal_connect (G_OBJECT (cover_menu),"activate",G_CALLBACK (img_save_cover),img_struct);
	}

	{
		GtkWidget *srt_menu = gtk_menu_item_new_with_mnemonic (_("Export _subtitles (.srt)..."));
		gtk_container_add (GTK_CONTAINER (menu1), srt_menu);
		g_signal_connect (G_OBJECT (srt_menu),"activate",G_CALLBACK (img_export_srt_dialog),img_struct);
	}

	separatormenuitem1 = gtk_separator_menu_item_new ();
	gtk_container_add (GTK_CONTAINER (menu1), separatormenuitem1);

	imagemenuitem5 = gtk_menu_item_new_with_mnemonic (_("_Quit"));
	gtk_container_add (GTK_CONTAINER (menu1), imagemenuitem5);
	g_signal_connect (G_OBJECT (imagemenuitem5),"activate",G_CALLBACK (img_quit_menu),img_struct);

	/* Slide menu */
	menuitem2 = gtk_menu_item_new_with_mnemonic (_("_Slide"));
	gtk_container_add (GTK_CONTAINER (img_struct->menubar), menuitem2);

	slide_menu = gtk_menu_new ();
	gtk_menu_item_set_submenu (GTK_MENU_ITEM (menuitem2), slide_menu);

	img_struct->cut = gtk_menu_item_new_with_mnemonic (_("Cu_t"));
	gtk_container_add (GTK_CONTAINER (slide_menu), img_struct->cut);
	gtk_widget_add_accelerator (img_struct->cut, "activate",img_struct->accel_group,GDK_KEY_x,GDK_CONTROL_MASK,GTK_ACCEL_VISIBLE);
	g_signal_connect (G_OBJECT (img_struct->cut), "activate", G_CALLBACK (img_slide_cut), img_struct);

	img_struct->copy = gtk_menu_item_new_with_mnemonic (_("Copy"));
	gtk_container_add (GTK_CONTAINER (slide_menu), img_struct->copy);
	gtk_widget_add_accelerator (img_struct->copy, "activate",img_struct->accel_group,GDK_KEY_c,GDK_CONTROL_MASK,GTK_ACCEL_VISIBLE);
	g_signal_connect (G_OBJECT (img_struct->copy), "activate", G_CALLBACK (img_slide_copy), img_struct);

	img_struct->paste = gtk_menu_item_new_with_mnemonic (_("Paste"));
	gtk_container_add (GTK_CONTAINER (slide_menu), img_struct->paste);
	gtk_widget_add_accelerator (img_struct->paste, "activate",img_struct->accel_group,GDK_KEY_v,GDK_CONTROL_MASK,GTK_ACCEL_VISIBLE);
	g_signal_connect (G_OBJECT (img_struct->paste), "activate", G_CALLBACK (img_slide_paste), img_struct);

	/* Zoom controls */
	menuitem1 = gtk_menu_item_new_with_mnemonic( _("_Zoom") );
	gtk_menu_shell_append( GTK_MENU_SHELL( slide_menu ), menuitem1 );

	menu3 = gtk_menu_new();
	gtk_menu_item_set_submenu( GTK_MENU_ITEM( menuitem1 ), menu3 );

	menuitem2 = gtk_menu_item_new_with_mnemonic(_("Zoom In"));
	gtk_widget_add_accelerator( menuitem2, "activate", img_struct->accel_group, GDK_KEY_plus,GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE );
	g_signal_connect( G_OBJECT( menuitem2 ), "activate", G_CALLBACK( img_zoom_in ), img_struct );
	gtk_menu_shell_append( GTK_MENU_SHELL( menu3 ), menuitem2 );

	menuitem2 = gtk_menu_item_new_with_mnemonic(_("Zoom Out"));
	gtk_widget_add_accelerator( menuitem2, "activate", img_struct->accel_group, GDK_KEY_minus, GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE );
	g_signal_connect( G_OBJECT( menuitem2 ), "activate", G_CALLBACK( img_zoom_out ), img_struct );
	gtk_menu_shell_append( GTK_MENU_SHELL( menu3 ), menuitem2 );

	menuitem2 = gtk_menu_item_new_with_mnemonic(_("Normal Size"));
	gtk_widget_add_accelerator( menuitem2, "activate", img_struct->accel_group, GDK_KEY_0,GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE );
	g_signal_connect( G_OBJECT( menuitem2 ), "activate",
					  G_CALLBACK( img_zoom_reset ), img_struct );
	gtk_menu_shell_append( GTK_MENU_SHELL( menu3 ), menuitem2 );

	add_slide = gtk_menu_item_new_with_mnemonic (_("Add empt_y slide"));
	gtk_container_add (GTK_CONTAINER (slide_menu), add_slide);
	gtk_widget_add_accelerator( add_slide, "activate", img_struct->accel_group,	GDK_KEY_y, GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE );
	g_signal_connect( G_OBJECT( add_slide ), "activate", G_CALLBACK( img_add_empty_slide ), img_struct );

	img_struct->edit_empty_slide = gtk_menu_item_new_with_mnemonic (_("Edit _empty slide"));
	gtk_container_add (GTK_CONTAINER (slide_menu), img_struct->edit_empty_slide);
	gtk_widget_set_sensitive(img_struct->edit_empty_slide, FALSE);
	gtk_widget_add_accelerator( img_struct->edit_empty_slide, "activate", img_struct->accel_group,	GDK_KEY_e, GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE );
	g_signal_connect( G_OBJECT( img_struct->edit_empty_slide ), "activate", G_CALLBACK( img_add_empty_slide ), img_struct );

	img_struct->remove_menu = gtk_menu_item_new_with_mnemonic (_("Dele_te"));
	gtk_container_add (GTK_CONTAINER (slide_menu), img_struct->remove_menu);
	gtk_widget_add_accelerator (img_struct->remove_menu,"activate",img_struct->accel_group, GDK_KEY_Delete,0,GTK_ACCEL_VISIBLE);
	g_signal_connect (G_OBJECT (img_struct->remove_menu),"activate",G_CALLBACK (img_delete_selected_slides),img_struct);

	img_struct->report_menu = gtk_menu_item_new_with_mnemonic (_("Repor_t"));
	gtk_container_add (GTK_CONTAINER (slide_menu), img_struct->report_menu);
	gtk_widget_add_accelerator( img_struct->report_menu, "activate", img_struct->accel_group, GDK_KEY_t, GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE );
	g_signal_connect (G_OBJECT (img_struct->report_menu),"activate",G_CALLBACK (img_show_slides_report_dialog),img_struct);

	flip_horizontally_menu = gtk_menu_item_new_with_mnemonic (_("_Flip horizontally"));
	gtk_container_add (GTK_CONTAINER (slide_menu),flip_horizontally_menu);
	gtk_widget_add_accelerator (flip_horizontally_menu,"activate",img_struct->accel_group, GDK_KEY_f,GDK_CONTROL_MASK,GTK_ACCEL_VISIBLE);
	g_signal_connect( G_OBJECT( flip_horizontally_menu ), "activate", G_CALLBACK( img_flip_horizontally), img_struct );

	rotate_left_menu = gtk_menu_item_new_with_mnemonic (_("Rotate co_unter-clockwise"));
	gtk_container_add (GTK_CONTAINER (slide_menu),rotate_left_menu);
	gtk_widget_add_accelerator (rotate_left_menu,"activate",img_struct->accel_group, GDK_KEY_u,GDK_CONTROL_MASK,GTK_ACCEL_VISIBLE);
	g_signal_connect( G_OBJECT( rotate_left_menu ), "activate", G_CALLBACK( img_rotate_slides_left), img_struct );

	rotate_right_menu = gtk_menu_item_new_with_mnemonic (_("_Rotate clockwise"));
	gtk_container_add (GTK_CONTAINER (slide_menu),rotate_right_menu);
	gtk_widget_add_accelerator (rotate_right_menu,"activate",img_struct->accel_group, GDK_KEY_r,GDK_CONTROL_MASK,GTK_ACCEL_VISIBLE);
	g_signal_connect( G_OBJECT( rotate_right_menu ), "activate", G_CALLBACK ( img_rotate_slides_right ), img_struct );

	{
		GtkWidget *sort_menu = gtk_menu_item_new_with_mnemonic (_("Sort by _date taken"));
		gtk_container_add (GTK_CONTAINER (slide_menu), sort_menu);
		gtk_widget_set_tooltip_text (sort_menu, _("Puts the slides in the order the photos were taken (camera date; file date when there is none)"));
		g_signal_connect (G_OBJECT (sort_menu), "activate", G_CALLBACK (img_sort_slides_by_date), img_struct);
	}
	{
		GtkWidget *fit_menu = gtk_menu_item_new_with_mnemonic (_("_Fit the photos to the music"));
		gtk_container_add (GTK_CONTAINER (slide_menu), fit_menu);
		gtk_widget_set_tooltip_text (fit_menu, _("Gives every photo the same length so the video ends together with the music"));
		g_signal_connect (G_OBJECT (fit_menu), "activate", G_CALLBACK (img_fit_photos_to_music), img_struct);
	}

	img_struct->select_all_menu = gtk_menu_item_new_with_mnemonic(_("Select All"));
	gtk_container_add (GTK_CONTAINER (slide_menu),img_struct->select_all_menu);
	gtk_widget_add_accelerator (img_struct->select_all_menu,"activate",img_struct->accel_group,GDK_KEY_a,GDK_CONTROL_MASK,GTK_ACCEL_VISIBLE);
	g_signal_connect (G_OBJECT (img_struct->select_all_menu),"activate",G_CALLBACK (img_select_all_thumbnails),img_struct);

	deselect_all_menu = gtk_menu_item_new_with_mnemonic (_("Un_select all"));
	gtk_container_add (GTK_CONTAINER (slide_menu),deselect_all_menu);
	gtk_widget_add_accelerator (deselect_all_menu,"activate",img_struct->accel_group,GDK_KEY_a,GDK_CONTROL_MASK | GDK_SHIFT_MASK,GTK_ACCEL_VISIBLE);
	g_signal_connect (G_OBJECT (deselect_all_menu),"activate",G_CALLBACK (img_unselect_all_thumbnails),img_struct);

	/* View menu */
	menuitem1 = gtk_menu_item_new_with_mnemonic (_("_View"));
	gtk_container_add (GTK_CONTAINER (img_struct->menubar), menuitem1);

	menu1 = gtk_menu_new ();
	gtk_menu_item_set_submenu (GTK_MENU_ITEM (menuitem1), menu1);

	img_struct->menu_preview_mode = gtk_radio_menu_item_new_with_label( NULL, _("Preview mode") );
	g_signal_connect( G_OBJECT( img_struct->menu_preview_mode ), "toggled", G_CALLBACK( img_toggle_mode ), img_struct );
	gtk_menu_shell_append( GTK_MENU_SHELL( menu1 ), img_struct->menu_preview_mode );

	img_struct->menu_overview_mode = gtk_radio_menu_item_new_with_label_from_widget( 
							GTK_RADIO_MENU_ITEM( img_struct->menu_preview_mode ), _("Overview mode") );
	gtk_menu_shell_append( GTK_MENU_SHELL( menu1 ), img_struct->menu_overview_mode );

	menuitem1 = gtk_menu_item_new_with_mnemonic( _("Preview _frame rate") );
	gtk_menu_shell_append( GTK_MENU_SHELL( menu1 ), menuitem1 );

	img_struct->fullscreen = gtk_menu_item_new_with_mnemonic (_("Fullscreen"));
	gtk_container_add (GTK_CONTAINER (menu1),img_struct->fullscreen);
	gtk_widget_add_accelerator (img_struct->fullscreen, "activate", img_struct->accel_group,GDK_KEY_F11,0,GTK_ACCEL_VISIBLE);
	g_signal_connect (G_OBJECT (img_struct->fullscreen),"activate", G_CALLBACK (img_go_fullscreen), img_struct);

	menu1 = gtk_menu_new();
	gtk_menu_item_set_submenu( GTK_MENU_ITEM( menuitem1 ), menu1 );

	{
		gint       i,
				   j;
		GtkWidget *item;
		gchar     *label;
		GSList    *group = NULL;

		for( i = 0, j = PREVIEW_FPS_MIN;
			 i < PREVIEW_FPS_NO_PRESETS;
			 i++, j += PREVIEW_FPS_STEP )
		{
			label = g_strdup_printf( ngettext( "%d frame per second",
											   "%d frames per second",
											   j ),
									 j );
			item = gtk_radio_menu_item_new_with_label( group, label );
			tmp_checks[i] = item;
			g_signal_connect( G_OBJECT( item ), "toggled",
							  G_CALLBACK( img_toggle_frame_rate ), img_struct );
			g_object_set_data( G_OBJECT( item ), "index",
							   GINT_TO_POINTER( j ) );
			gtk_menu_shell_append( GTK_MENU_SHELL( menu1 ), item );
			g_free( label );
			group = gtk_radio_menu_item_get_group( GTK_RADIO_MENU_ITEM( item ) );
		}
	}

	gtk_container_add( GTK_CONTAINER( img_struct->menubar ), img_undo_menu_new( img_struct ) );

	/* Language menu */
	gtk_container_add( GTK_CONTAINER( img_struct->menubar ), img_language_menu_new( img_struct ) );

	/* Help menu */
	menuitem3 = gtk_menu_item_new_with_mnemonic (_("_Help"));
	gtk_container_add (GTK_CONTAINER (img_struct->menubar), menuitem3);
	menu3 = gtk_menu_new ();
	gtk_menu_item_set_submenu (GTK_MENU_ITEM (menuitem3), menu3);

	contents = gtk_menu_item_new_with_mnemonic (_("Contents"));
	gtk_container_add (GTK_CONTAINER (menu3),contents);
	gtk_widget_add_accelerator (contents,"activate",img_struct->accel_group,GDK_KEY_F1,0,GTK_ACCEL_VISIBLE);
	g_signal_connect (G_OBJECT (contents),"activate",G_CALLBACK (img_show_uri),img_struct);

	{
		GtkWidget *keys = gtk_menu_item_new_with_mnemonic (_("_Keyboard shortcuts"));
		gtk_container_add (GTK_CONTAINER (menu3), keys);
		gtk_widget_add_accelerator (keys, "activate", img_struct->accel_group, GDK_KEY_question, GDK_CONTROL_MASK | GDK_SHIFT_MASK, GTK_ACCEL_VISIBLE);
		gtk_widget_add_accelerator (keys, "activate", img_struct->accel_group, GDK_KEY_slash, GDK_CONTROL_MASK, 0);
		g_signal_connect (G_OBJECT (keys), "activate", G_CALLBACK (img_show_shortcuts), img_struct);
	}

	about = gtk_menu_item_new_with_mnemonic (_("About"));
	gtk_container_add (GTK_CONTAINER (menu3), about);
	gtk_widget_show_all (img_struct->menubar);
	g_signal_connect (G_OBJECT (about),"activate",G_CALLBACK (img_show_about_dialog),img_struct);

	/* Hamburger button with the application menu */
	main_menu_popover = gtk_popover_new ();
	gtk_popover_set_child (GTK_POPOVER (main_menu_popover), img_struct->menubar);
	menu_button = gtk_menu_button_new ();
	gtk_menu_button_set_icon_name (GTK_MENU_BUTTON (menu_button), "open-menu-symbolic");
	gtk_menu_button_set_popover (GTK_MENU_BUTTON (menu_button), main_menu_popover);
	gtk_widget_set_tooltip_text (menu_button, _("Main menu"));
	gtk_header_bar_pack_end (GTK_HEADER_BAR (header_bar), menu_button);

	/* Create the toolbar */
	img_struct->toolbar = gtk_toolbar_new ();
	/* packed into the floating bars at the end of the function */
	gtk_toolbar_set_style (GTK_TOOLBAR (img_struct->toolbar), GTK_TOOLBAR_ICONS);
	gtk_widget_set_margin_start (img_struct->toolbar, 6);
	gtk_widget_set_margin_end (img_struct->toolbar, 6);
	gtk_widget_set_margin_top (img_struct->toolbar, 4);
	gtk_widget_set_margin_bottom (img_struct->toolbar, 4);

	image_buttons = gtk_image_new_from_icon_name ("document-new", GTK_ICON_SIZE_BUTTON);
	new_button = gtk_tool_button_new(image_buttons, NULL);
	gtk_header_bar_pack_start (GTK_HEADER_BAR (header_bar), new_button);
	gtk_widget_set_tooltip_text(GTK_WIDGET(new_button), _("Create a new slideshow"));
	g_signal_connect (G_OBJECT (new_button),"clicked",G_CALLBACK (img_new_slideshow),img_struct);

	image_buttons = gtk_image_new_from_icon_name ("document-open", GTK_ICON_SIZE_BUTTON);
	img_struct->open_button = gtk_tool_button_new(image_buttons, NULL);
	gtk_header_bar_pack_start (GTK_HEADER_BAR (header_bar), img_struct->open_button);
	gtk_widget_set_tooltip_text(GTK_WIDGET(img_struct->open_button), _("Open a slideshow"));
	g_signal_connect (G_OBJECT (img_struct->open_button),"clicked",G_CALLBACK (img_choose_slideshow_filename),img_struct);

	image_buttons = gtk_image_new_from_icon_name ("document-save", GTK_ICON_SIZE_BUTTON);
	img_struct->save_button =  gtk_tool_button_new(image_buttons, NULL);
	gtk_header_bar_pack_start (GTK_HEADER_BAR (header_bar), img_struct->save_button);
	gtk_widget_set_tooltip_text(GTK_WIDGET(img_struct->save_button), _("Save the slideshow"));
	g_signal_connect (G_OBJECT (img_struct->save_button),"clicked",G_CALLBACK (img_choose_slideshow_filename),img_struct);

	/* Add pictures / video / music, then the video properties: labelled buttons in the header bar */
	import_button = img_header_button_new ("insert-image", _("Add pictures"));
	gtk_header_bar_pack_start (GTK_HEADER_BAR (header_bar), import_button);
	gtk_widget_set_tooltip_text(import_button, _("Import pictures"));
	g_signal_connect ((gpointer)import_button, "clicked", G_CALLBACK (img_add_slides_thumbnails),img_struct);

	{
		GtkWidget *video_button = img_header_button_new ("video-x-generic", _("Add video"));
		gtk_header_bar_pack_start (GTK_HEADER_BAR (header_bar), video_button);
		gtk_widget_set_tooltip_text(video_button, _("Import video clips. They are slides like the pictures, with transitions, sound and models."));
		g_signal_connect ((gpointer)video_button, "clicked", G_CALLBACK (img_video_import),img_struct);
	}

	import_audio_button = img_header_button_new ("audio-x-generic", _("Add music"));
	gtk_header_bar_pack_start (GTK_HEADER_BAR (header_bar), import_audio_button);
	gtk_widget_set_tooltip_text(import_audio_button, _("Import music"));
	g_signal_connect(G_OBJECT(import_audio_button), "clicked", G_CALLBACK(img_select_audio_files_to_add), img_struct);

	{
		GtkWidget *vp_button = img_header_button_new ("applications-multimedia", _("Video properties"));
		gtk_header_bar_pack_start (GTK_HEADER_BAR (header_bar), vp_button);
		gtk_widget_set_tooltip_text(vp_button, _("Choose the kind of video (social, academic, personal), format and size. Templates and transitions follow your choice."));
		g_signal_connect (G_OBJECT (vp_button), "clicked", G_CALLBACK (img_project_properties), img_struct);
	}

	image_buttons = gtk_image_new_from_icon_name("edit-delete", GTK_ICON_SIZE_BUTTON); 
	remove_button = gtk_tool_button_new(image_buttons, NULL);
	gtk_toolbar_insert(GTK_TOOLBAR(img_struct->toolbar), remove_button, -1);
	gtk_widget_set_tooltip_text(GTK_WIDGET(remove_button), _("Delete the selected slides"));
	g_signal_connect (G_OBJECT (remove_button),"clicked",G_CALLBACK (img_delete_selected_slides),img_struct);

	flip_button = GTK_WIDGET (gtk_tool_button_new(
		    img_load_icon_from_theme(icon_theme, "object-flip-horizontal", 22) ,""));
	gtk_container_add (GTK_CONTAINER (img_struct->toolbar),flip_button);
	gtk_widget_set_tooltip_text(flip_button, _("Flip horizontally the selected slides"));
	g_signal_connect (G_OBJECT (flip_button),"clicked",G_CALLBACK (img_flip_horizontally),img_struct);

	rotate_left_button = GTK_WIDGET (gtk_tool_button_new(
		    img_load_icon_from_theme(icon_theme, "object-rotate-left", 22) ,""));
	gtk_container_add (GTK_CONTAINER (img_struct->toolbar), rotate_left_button);
	gtk_widget_set_tooltip_text( rotate_left_button,
								 _("Rotate the slide 90 degrees to the left") );
	g_signal_connect( G_OBJECT( rotate_left_button ), "clicked",
					  G_CALLBACK (img_rotate_slides_left ), img_struct );
	
	rotate_right_button = GTK_WIDGET (gtk_tool_button_new(
		    img_load_icon_from_theme(icon_theme, "object-rotate-right", 22) ,""));
	gtk_container_add (GTK_CONTAINER (img_struct->toolbar),rotate_right_button);
	gtk_widget_set_tooltip_text( rotate_right_button,
								 _("Rotate the slide 90 degrees to the right") );
	g_signal_connect( G_OBJECT( rotate_right_button ), "clicked",
					  G_CALLBACK( img_rotate_slides_right ), img_struct );


	image_buttons = gtk_image_new_from_icon_name ("zoom-in", GTK_ICON_SIZE_BUTTON);
	zoom_in_button = gtk_tool_button_new(image_buttons, NULL);
	gtk_toolbar_insert(GTK_TOOLBAR(img_struct->toolbar), zoom_in_button, -1);
	gtk_widget_set_tooltip_text(GTK_WIDGET(zoom_in_button), _("Zoom In"));
	g_signal_connect (G_OBJECT (zoom_in_button),"clicked",G_CALLBACK (img_zoom_in),img_struct);

	image_buttons = gtk_image_new_from_icon_name("zoom-out", GTK_ICON_SIZE_BUTTON);
	zoom_out_button = gtk_tool_button_new(image_buttons, NULL);
	gtk_toolbar_insert(GTK_TOOLBAR(img_struct->toolbar), zoom_out_button, -1);
	gtk_widget_set_tooltip_text(GTK_WIDGET(zoom_out_button), _("Zoom Out"));
	g_signal_connect (G_OBJECT (zoom_out_button),"clicked",G_CALLBACK (img_zoom_out),img_struct);

	image_buttons = gtk_image_new_from_icon_name("zoom-original", GTK_ICON_SIZE_BUTTON);
	zoom_normal = gtk_tool_button_new(image_buttons, NULL); 
	gtk_toolbar_insert(GTK_TOOLBAR(img_struct->toolbar), zoom_normal, -1);
	gtk_widget_set_tooltip_text(GTK_WIDGET(zoom_normal), _("Normal Size"));
	g_signal_connect (G_OBJECT (zoom_normal),"clicked",G_CALLBACK (img_zoom_reset),img_struct);

    
    image_buttons = gtk_image_new_from_icon_name ("zoom-fit-best", GTK_ICON_SIZE_BUTTON);
    zoom_fit = gtk_tool_button_new(image_buttons, NULL);
	gtk_toolbar_insert(GTK_TOOLBAR(img_struct->toolbar), zoom_fit, -1);
    gtk_widget_set_tooltip_text(GTK_WIDGET(zoom_fit), _("Fit Zoom in Window"));
    g_signal_connect (G_OBJECT (zoom_fit),"clicked",G_CALLBACK (img_zoom_fit),img_struct);

	export_button = gtk_button_new_with_label (_("Export"));
	gtk_widget_add_css_class (export_button, "suggested-action");
	gtk_widget_set_tooltip_text (export_button, _("Export the slideshow as a video"));
	g_signal_connect (G_OBJECT (export_button), "clicked", G_CALLBACK (img_exporter), img_struct);
	gtk_header_bar_pack_end (GTK_HEADER_BAR (header_bar), export_button);

	/* Save image sits next to Export: both give a file out of the project */
	{
		GtkWidget *snap_button = img_header_button_new ("camera-photo", _("Save image"));
		gtk_header_bar_pack_end (GTK_HEADER_BAR (header_bar), snap_button);
		gtk_widget_set_tooltip_text(snap_button, _("Save the selected slides as pictures (PNG or JPEG), for posts, covers and thumbnails."));
		g_signal_connect ((gpointer)snap_button, "clicked", G_CALLBACK (img_save_images),img_struct);
	}


	image_buttons = gtk_image_new_from_icon_name("media-playback-start", GTK_ICON_SIZE_BUTTON);
	img_struct->preview_button = gtk_tool_button_new(image_buttons, NULL);
	gtk_widget_remove_css_class (img_struct->preview_button, "flat");
	gtk_header_bar_pack_end (GTK_HEADER_BAR (header_bar), img_struct->preview_button);
	gtk_widget_set_tooltip_text(GTK_WIDGET(img_struct->preview_button), _("Starts the preview without music"));
	g_signal_connect (G_OBJECT (img_struct->preview_button),"clicked",G_CALLBACK (img_start_stop_preview),img_struct);

	separatortoolitem = GTK_WIDGET (gtk_separator_tool_item_new());
	gtk_container_add (GTK_CONTAINER (img_struct->toolbar),separatortoolitem);

	image_buttons = gtk_image_new_from_icon_name("go-first", GTK_ICON_SIZE_MENU);
	first_slide = gtk_tool_button_new(image_buttons, NULL);
	gtk_toolbar_insert(GTK_TOOLBAR(img_struct->toolbar), first_slide, -1);
	gtk_widget_set_tooltip_text(GTK_WIDGET(first_slide), _("Go to the first slide of the slideshow"));
	g_signal_connect (G_OBJECT (first_slide),"clicked",G_CALLBACK (img_goto_first_slide),img_struct);

	image_buttons = gtk_image_new_from_icon_name("go-previous", GTK_ICON_SIZE_MENU);
	prev_slide = gtk_tool_button_new(image_buttons, NULL);
	gtk_toolbar_insert(GTK_TOOLBAR(img_struct->toolbar), prev_slide, -1);
	gtk_widget_set_tooltip_text(GTK_WIDGET(prev_slide), _("Go to the previous slide of the slideshow") );
	g_signal_connect (G_OBJECT (prev_slide),"clicked",G_CALLBACK (img_goto_prev_slide),img_struct);

	toolbutton_slide_goto = GTK_WIDGET(gtk_tool_item_new ());
	gtk_container_add (GTK_CONTAINER (img_struct->toolbar), toolbutton_slide_goto);
 
	img_struct->slide_number_entry = gtk_entry_new();
	gtk_accessible_update_property(GTK_ACCESSIBLE(img_struct->slide_number_entry), GTK_ACCESSIBLE_PROPERTY_DESCRIPTION, _("Current slide number"), -1);
	gtk_entry_set_max_length(img_struct->slide_number_entry, 4);
	gtk_entry_set_width_chars(GTK_ENTRY (img_struct->slide_number_entry), 6);
	gtk_container_add(GTK_CONTAINER(toolbutton_slide_goto),img_struct->slide_number_entry);
	g_signal_connect(G_OBJECT (img_struct->slide_number_entry), "activate", G_CALLBACK(img_goto_line_entry_activate), img_struct);
	g_signal_connect(G_OBJECT (img_struct->slide_number_entry), "insert-text", G_CALLBACK (img_check_numeric_entry), NULL );

	toolbutton_slide_goto = GTK_WIDGET(gtk_tool_item_new ());
	gtk_container_add (GTK_CONTAINER (img_struct->toolbar), toolbutton_slide_goto);

	label_of = gtk_label_new(_(" of "));
	gtk_container_add (GTK_CONTAINER (toolbutton_slide_goto),label_of);

	toolbutton_slide_goto = GTK_WIDGET(gtk_tool_item_new ());
	gtk_container_add (GTK_CONTAINER (img_struct->toolbar), toolbutton_slide_goto);

	img_struct->total_slide_number_label = gtk_label_new(NULL);
	gtk_accessible_update_property(GTK_ACCESSIBLE(img_struct->total_slide_number_label), GTK_ACCESSIBLE_PROPERTY_DESCRIPTION, _("Total number of slides"), -1);
	gtk_container_add (GTK_CONTAINER (toolbutton_slide_goto),img_struct->total_slide_number_label);

	image_buttons = gtk_image_new_from_icon_name("go-next", GTK_ICON_SIZE_MENU); 
	next_slide = gtk_tool_button_new(image_buttons, NULL);
	gtk_toolbar_insert(GTK_TOOLBAR(img_struct->toolbar), next_slide, -1);
	gtk_widget_set_tooltip_text(GTK_WIDGET(next_slide), _("Go to the next slide of the slideshow") );
	g_signal_connect (G_OBJECT (next_slide),"clicked",G_CALLBACK (img_goto_next_slide),img_struct);

	image_buttons = gtk_image_new_from_icon_name("go-last", GTK_ICON_SIZE_MENU);
	last_slide = gtk_tool_button_new(image_buttons, NULL);
	gtk_toolbar_insert(GTK_TOOLBAR(img_struct->toolbar), last_slide, -1);
	gtk_widget_set_tooltip_text(GTK_WIDGET(last_slide), _("Go to the last slide of the slideshow") );
	g_signal_connect (G_OBJECT (last_slide),"clicked",G_CALLBACK (img_goto_last_slide),img_struct);

	gtk_widget_show_all (img_struct->toolbar);

	/* Create the image area and the other widgets */
	img_struct->paned = gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
	/* preview and side panel above, thumbnails / timeline below: the divider
	 * between them can be dragged up or down */
	vpaned = gtk_paned_new( GTK_ORIENTATION_VERTICAL );
	gtk_widget_set_vexpand( vpaned, TRUE );
	gtk_box_pack_start (GTK_BOX (vbox1), vpaned, TRUE, TRUE, 0);
	gtk_paned_set_start_child( GTK_PANED( vpaned ), img_struct->paned );
	gtk_paned_set_resize_start_child( GTK_PANED( vpaned ), TRUE );
	gtk_paned_set_shrink_start_child( GTK_PANED( vpaned ), FALSE );

	modes_vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_paned_add1( GTK_PANED( img_struct->paned ), modes_vbox );

	swindow = gtk_scrolled_window_new(NULL, NULL);
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(swindow), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
	gtk_box_pack_start( GTK_BOX( modes_vbox ), swindow, TRUE, TRUE, 0 );
	img_struct->prev_root = swindow;
	gtk_widget_add_css_class (modes_vbox, "preview-stage");

	/* Player bar under the preview: back to the start, play / pause and the clock */
	{
		GtkWidget *bar = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
		GtkWidget *rew = img_tl_icon_button_new (IMG_ICON_START);
		GtkWidget *back = img_tl_icon_button_new (IMG_ICON_BACK);
		GtkWidget *play = gtk_button_new_from_icon_name ("media-playback-start-symbolic");
		GtkWidget *fwd = img_tl_icon_button_new (IMG_ICON_FWD);
		GtkWidget *clock = gtk_label_new ("0:00.0 / 0:00.0");

		gtk_widget_add_css_class (bar, "preview-bar");
		gtk_widget_set_halign (bar, GTK_ALIGN_CENTER);
		gtk_widget_set_vexpand (bar, FALSE);
		gtk_button_set_has_frame (GTK_BUTTON (rew), FALSE);
		gtk_button_set_has_frame (GTK_BUTTON (back), FALSE);
		gtk_button_set_has_frame (GTK_BUTTON (play), FALSE);
		gtk_button_set_has_frame (GTK_BUTTON (fwd), FALSE);
		gtk_widget_set_tooltip_text (rew, _("Back to the start"));
		gtk_widget_set_tooltip_text (back, _("Back 5 seconds (J)"));
		gtk_widget_set_tooltip_text (play, _("Play with music / pause (Space). Play goes on from where it was paused. K pauses, L plays."));
		gtk_widget_set_tooltip_text (fwd, _("Forward 5 seconds"));
		gtk_widget_set_tooltip_text (clock, _("Current time / length of the video"));
		gtk_widget_set_margin_start (clock, 8);
		g_signal_connect (rew, "clicked", G_CALLBACK (img_preview_bar_rewind), img_struct);
		g_signal_connect (back, "clicked", G_CALLBACK (img_preview_bar_back), img_struct);
		g_signal_connect (play, "clicked", G_CALLBACK (img_preview_bar_play), img_struct);
		g_signal_connect (fwd, "clicked", G_CALLBACK (img_preview_bar_fwd), img_struct);
		gtk_box_append (GTK_BOX (bar), rew);
		gtk_box_append (GTK_BOX (bar), back);
		gtk_box_append (GTK_BOX (bar), play);
		gtk_box_append (GTK_BOX (bar), fwd);
		gtk_box_append (GTK_BOX (bar), clock);
		gtk_box_append (GTK_BOX (modes_vbox), bar);
		img_timeline_set_preview_clock (clock);
		img_timeline_set_preview_play (play);
	}

	/* The scrolled window wraps non scrollable children in its own viewport */
	img_struct->viewport_align = gtk_box_new( GTK_ORIENTATION_VERTICAL, 0 );
	gtk_container_add( GTK_CONTAINER( swindow ), img_struct->viewport_align );

	gtk_widget_set_halign(img_struct->viewport_align, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(img_struct->viewport_align, GTK_ALIGN_CENTER);
	
	gtk_widget_set_hexpand(img_struct->viewport_align, FALSE);
	gtk_widget_set_vexpand(img_struct->viewport_align, FALSE);
	

	img_struct->image_area = gtk_drawing_area_new();
	gtk_container_add(GTK_CONTAINER(img_struct->viewport_align), img_struct->image_area);
	img_struct->image_area_zoom = 1.0;
	gtk_widget_set_size_request( img_struct->image_area, img_struct->video_size[0], img_struct->video_size[1] );
	gtk_drawing_area_set_draw_func( GTK_DRAWING_AREA( img_struct->image_area ),
									img_on_draw_event, img_struct, NULL );
	{
		GtkGesture *drag = gtk_gesture_drag_new();
		GtkEventController *scroll;

		gtk_gesture_single_set_button( GTK_GESTURE_SINGLE( drag ), GDK_BUTTON_PRIMARY );
		g_signal_connect( drag, "drag-begin",  G_CALLBACK( img_image_area_button_press ),   img_struct );
		g_signal_connect( drag, "drag-update", G_CALLBACK( img_image_area_motion ),        img_struct );
		g_signal_connect( drag, "drag-end",    G_CALLBACK( img_image_area_button_release ), img_struct );
		gtk_widget_add_controller( img_struct->image_area, GTK_EVENT_CONTROLLER( drag ) );
		{
			/* the pointer shows what a drag would do (move, resize) */
			GtkEventController *hover = gtk_event_controller_motion_new();
			g_signal_connect_swapped( hover, "motion", G_CALLBACK( img_image_area_hover ), img_struct );
			gtk_widget_add_controller( img_struct->image_area, hover );
			gtk_widget_set_focusable( img_struct->image_area, TRUE );
		}

		scroll = gtk_event_controller_scroll_new( GTK_EVENT_CONTROLLER_SCROLL_VERTICAL );
		g_signal_connect( scroll, "scroll", G_CALLBACK( img_image_area_scroll ), img_struct );
		gtk_widget_add_controller( img_struct->image_area, scroll );
	}
	
	vbox_frames = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
	scrollable_window = gtk_scrolled_window_new(NULL, NULL);
	g_object_set (G_OBJECT (scrollable_window),"hscrollbar-policy",GTK_POLICY_NEVER,"vscrollbar-policy",GTK_POLICY_AUTOMATIC,NULL);
	gtk_container_add (GTK_CONTAINER (scrollable_window), vbox_frames);
	
	video_tab = gtk_label_new (_("Video"));
	img_struct->notebook = gtk_notebook_new();
	gtk_paned_add2( GTK_PANED( img_struct->paned ), img_struct->notebook );
	gtk_notebook_append_page(GTK_NOTEBOOK(img_struct->notebook), scrollable_window, video_tab);

	viewport = gtk_scrolled_window_get_child(GTK_SCROLLED_WINDOW(scrollable_window));
	gtk_viewport_set_shadow_type(GTK_VIEWPORT(viewport), GTK_SHADOW_NONE);
	gtk_container_set_border_width( GTK_CONTAINER( viewport ), 5 );

	/* Slide frame */
	frame1 = img_section_new ();
	gtk_box_pack_start (GTK_BOX (vbox_frames), frame1, FALSE, FALSE, 0);

	frame_label = gtk_label_new (_("<b>Transition and duration</b>"));
	gtk_expander_set_label_widget (GTK_EXPANDER (frame1), frame_label);
	gtk_label_set_use_markup (GTK_LABEL (frame_label), TRUE);
	gtk_widget_set_margin_start(frame_label, 2);
	gtk_widget_set_margin_top(frame_label, 2);

	vbox_info_slide = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	gtk_container_add(GTK_CONTAINER(frame1), vbox_info_slide);
	gtk_widget_set_halign(GTK_WIDGET(vbox_info_slide), GTK_ALIGN_FILL);
	gtk_widget_set_margin_top(GTK_WIDGET(vbox_info_slide), 2);
	gtk_widget_set_margin_bottom(GTK_WIDGET(vbox_info_slide), 2);
	gtk_widget_set_margin_start(GTK_WIDGET(vbox_info_slide), 5);
	gtk_widget_set_margin_end(GTK_WIDGET(vbox_info_slide), 5);
	gtk_container_set_border_width (GTK_CONTAINER (vbox_info_slide), 2);

	/* Transition types label */
	transition_label = gtk_label_new (_("Transition Type:"));
	gtk_box_pack_start (GTK_BOX (vbox_info_slide), transition_label, FALSE, FALSE, 0);
	gtk_label_set_xalign(GTK_LABEL(transition_label), 0);
	gtk_label_set_yalign(GTK_LABEL(transition_label), -1);

	/* Slide selected, slide resolution, slide type and slide total duration */
	table = gtk_table_new (5, 2, FALSE);
	gtk_box_pack_start (GTK_BOX (vbox_info_slide), table, TRUE, TRUE, 0);
	gtk_table_set_row_spacings (GTK_TABLE (table), 4);
	gtk_table_set_col_spacings (GTK_TABLE (table), 4);

	/* Transition type */
	img_struct->transition_type = _gtk_combo_box_new_text( TRUE );
	gtk_accessible_update_property(GTK_ACCESSIBLE(img_struct->transition_type), GTK_ACCESSIBLE_PROPERTY_DESCRIPTION, _("Transition type"), -1);
	/* The combo box keeps the transitions model and all the existing logic; it
	 * is not shown. The grid based picker is what the user interacts with. */
	g_object_ref_sink (img_struct->transition_type);
	gtk_table_attach (GTK_TABLE (table), img_transition_picker_new (img_struct->transition_type), 0, 1, 0, 1,(GtkAttachOptions) (GTK_FILL),(GtkAttachOptions) (GTK_FILL), 0, 0);
	gtk_tree_sortable_set_sort_column_id(GTK_TREE_SORTABLE(gtk_combo_box_get_model(GTK_COMBO_BOX(img_struct->transition_type))),
										1, GTK_SORT_ASCENDING);
	gtk_tree_sortable_set_sort_func(GTK_TREE_SORTABLE(gtk_combo_box_get_model(GTK_COMBO_BOX(img_struct->transition_type))),1, img_sort_none_before_other,NULL,NULL);

	gtk_widget_set_sensitive(img_struct->transition_type, FALSE);
	g_signal_connect (G_OBJECT (img_struct->transition_type), "changed",G_CALLBACK (img_combo_box_transition_type_changed),img_struct);

	img_struct->random_button = gtk_button_new_with_mnemonic (_("Random"));
	gtk_widget_set_tooltip_text(img_struct->random_button,_("Photeko randomly decides which transition to apply"));
	gtk_table_attach (GTK_TABLE (table), img_struct->random_button, 1, 2, 0, 1,(GtkAttachOptions) (GTK_FILL),(GtkAttachOptions) (GTK_FILL), 0, 0);   /* as tall as the transition button */
	gtk_widget_set_sensitive(img_struct->random_button, FALSE);
	g_signal_connect (G_OBJECT (img_struct->random_button),"clicked",G_CALLBACK (img_random_button_clicked),img_struct);

	/* Transition duration */
	trans_duration_label = gtk_label_new (_("Transition Speed:"));
	gtk_table_attach (GTK_TABLE (table), trans_duration_label, 0, 1, 1, 2,(GtkAttachOptions) (GTK_FILL),(GtkAttachOptions) (0), 0, 0);
	gtk_label_set_xalign(GTK_LABEL(trans_duration_label), 0);
	gtk_label_set_yalign(GTK_LABEL(trans_duration_label), 0.5);

	img_struct->trans_duration = _gtk_combo_box_new_text(FALSE);
	/* Hidden: it keeps the logic; the three buttons below are what people use */
	g_object_ref_sink (img_struct->trans_duration);
	{
		GtkWidget *chips = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
		const gchar *names[3] = { N_("Fast"), N_("Normal"), N_("Slow") };
		gint ci;

		gtk_widget_add_css_class (chips, "linked");
		for (ci = 0; ci < 3; ci++)
		{
			speed_chips[ci] = gtk_toggle_button_new_with_label (gettext (names[ci]));
			gtk_widget_set_hexpand (speed_chips[ci], TRUE);
			if (ci > 0)
				gtk_toggle_button_set_group ((GtkToggleButton *) speed_chips[ci], (GtkToggleButton *) speed_chips[0]);
			g_object_set_data (G_OBJECT (speed_chips[ci]), "speed-index", GINT_TO_POINTER (ci));
			g_signal_connect (speed_chips[ci], "toggled", G_CALLBACK (img_speed_chip_toggled), img_struct);
			gtk_box_append (GTK_BOX (chips), speed_chips[ci]);
		}
		/* Free length in seconds; the three buttons are presets (1, 4 and 8 s) */
		img_struct->trans_secs = gtk_spin_button_new_with_range (0.5, 10.0, 0.1);
		gtk_spin_button_set_digits (GTK_SPIN_BUTTON (img_struct->trans_secs), 1);
		gtk_spin_button_set_value (GTK_SPIN_BUTTON (img_struct->trans_secs), NORMAL);
		gtk_widget_set_margin_start (img_struct->trans_secs, 6);
		gtk_widget_set_tooltip_text (img_struct->trans_secs, _("Transition length in seconds (Fast = 1, Normal = 4, Slow = 8). You can also drag the edge of the transition on the timeline."));
		g_signal_connect (img_struct->trans_secs, "value-changed", G_CALLBACK (img_trans_secs_changed), img_struct);
		gtk_box_append (GTK_BOX (chips), img_struct->trans_secs);
		gtk_toggle_button_set_active (GTK_TOGGLE_BUTTON (speed_chips[1]), TRUE);
		g_object_bind_property (img_struct->trans_duration, "sensitive", chips, "sensitive", G_BINDING_SYNC_CREATE);
		g_signal_connect (img_struct->trans_duration, "changed", G_CALLBACK (img_speed_combo_sync), NULL);
		gtk_table_attach (GTK_TABLE (table), chips, 1, 2, 1, 2,(GtkAttachOptions) (GTK_FILL),(GtkAttachOptions) (GTK_FILL), 0, 0);
	}
	{
		GtkTreeIter   iter;
		GtkListStore *store = GTK_LIST_STORE( gtk_combo_box_get_model( GTK_COMBO_BOX( img_struct->trans_duration ) ) );

		gtk_list_store_append( store, &iter );
		gtk_list_store_set( store, &iter, 0, _("Fast"), -1 );
		gtk_list_store_append( store, &iter );
		gtk_list_store_set( store, &iter, 0, _("Normal"), -1 );
		gtk_list_store_append( store, &iter );
		gtk_list_store_set( store, &iter, 0, _("Slow"), -1 );
	}
	gtk_combo_box_set_active(GTK_COMBO_BOX(img_struct->trans_duration),1);
	gtk_widget_set_sensitive(img_struct->trans_duration, FALSE);
	g_signal_connect (G_OBJECT (img_struct->trans_duration),"changed",G_CALLBACK (img_combo_box_speed_changed),img_struct);

	/* Slide duration */
	duration_label = gtk_label_new (_("Slide Duration in sec:"));
	gtk_table_attach (GTK_TABLE (table), duration_label, 0, 1, 2, 3,(GtkAttachOptions) (GTK_FILL),(GtkAttachOptions) (0), 0, 0);
	gtk_label_set_xalign(GTK_LABEL(duration_label), 0);
	gtk_label_set_yalign(GTK_LABEL(duration_label), 0.5);

	GtkAdjustment *adj = (GtkAdjustment *) gtk_adjustment_new (0.10, 0.01, 9999.0, 0.01, 1.0, 0.0);
	img_struct->duration = gtk_spin_button_new (adj, 1.0, 2);
	gtk_table_attach (GTK_TABLE (table), img_struct->duration, 1, 2, 2, 3,(GtkAttachOptions) (GTK_FILL),(GtkAttachOptions) (0), 0, 0);
	gtk_widget_set_sensitive(img_struct->duration, FALSE);
	gtk_spin_button_set_numeric(GTK_SPIN_BUTTON (img_struct->duration),TRUE);
	g_signal_connect (G_OBJECT (img_struct->duration),"value-changed",G_CALLBACK (img_spinbutton_value_changed),img_struct);

	/* Slide Total Duration */
	total_time = gtk_label_new (_("Slideshow Length:"));
	gtk_table_attach (GTK_TABLE (table), total_time, 0, 1, 3, 4,(GtkAttachOptions) (GTK_FILL),(GtkAttachOptions) (0), 0, 0);
	gtk_label_set_xalign(GTK_LABEL(total_time), 0);
	gtk_label_set_yalign(GTK_LABEL(total_time), 0.5);

	img_struct->total_time_data = gtk_label_new ("");
	gtk_table_attach (GTK_TABLE (table), img_struct->total_time_data, 1, 2, 3, 4,(GtkAttachOptions) (GTK_FILL),(GtkAttachOptions) (0), 0, 0);
	gtk_label_set_xalign(GTK_LABEL(img_struct->total_time_data), 0);
	gtk_label_set_yalign(GTK_LABEL(img_struct->total_time_data), 0.5);

	{
		GtkWidget *all = gtk_button_new_with_label (_("Apply transition and speed to all slides"));
		gtk_widget_set_tooltip_text (all, _("Copies this slide's transition and speed to every slide of the video"));
		g_signal_connect (all, "clicked", G_CALLBACK (img_apply_transition_to_all), img_struct);
		gtk_table_attach (GTK_TABLE (table), all, 0, 2, 4, 5,(GtkAttachOptions) (GTK_FILL),(GtkAttachOptions) (0), 0, 0);
	}

	/* Slide motion frame */
	frame2 = img_section_new ();
	gtk_box_pack_start (GTK_BOX (vbox_frames), frame2, FALSE, FALSE, 0);

	frame_label = gtk_label_new (_("<b>Advanced: stop points</b>"));
	gtk_expander_set_label_widget (GTK_EXPANDER (frame2), frame_label);
	gtk_label_set_use_markup (GTK_LABEL (frame_label), TRUE);
	gtk_widget_set_margin_start(frame_label, 2);
	gtk_widget_set_margin_top(frame_label, 2);

	vbox_slide_motion = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	gtk_container_add(GTK_CONTAINER(frame2), vbox_slide_motion);
	gtk_expander_set_expanded (GTK_EXPANDER (frame2), FALSE);

	/* One-click reframing: zoom so the photo fills the video, then drag the
	 * preview to choose which part stays visible. */
	img_struct->ken_fill = gtk_button_new_with_label( _("Fill the frame (no bars)") );
	gtk_widget_set_tooltip_text( img_struct->ken_fill,
		_("Zooms the photo until it fills the whole video. Then drag the picture in the preview to choose which part appears.") );
	g_signal_connect( G_OBJECT( img_struct->ken_fill ), "clicked",
					  G_CALLBACK( img_fill_frame ), img_struct );
	gtk_box_pack_start( GTK_BOX( vbox_slide_motion ), img_struct->ken_fill, FALSE, FALSE, 0 );
	{
		GtkWidget *hint = gtk_label_new( _("Then drag the preview to choose the visible part.") );
		gtk_label_set_xalign( GTK_LABEL( hint ), 0 );
		gtk_label_set_wrap( GTK_LABEL( hint ), TRUE );
		gtk_widget_add_css_class( hint, "dim-label" );
		gtk_box_pack_start( GTK_BOX( vbox_slide_motion ), hint, FALSE, FALSE, 0 );
	}
	gtk_widget_set_halign(GTK_WIDGET(vbox_slide_motion), GTK_ALIGN_FILL);
	gtk_widget_set_margin_top(GTK_WIDGET(vbox_slide_motion), 2);
	gtk_widget_set_margin_bottom(GTK_WIDGET(vbox_slide_motion), 2);
	gtk_widget_set_margin_start(GTK_WIDGET(vbox_slide_motion), 5);
	gtk_widget_set_margin_end(GTK_WIDGET(vbox_slide_motion), 5);

	hbox_stop_points = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 5);
	gtk_box_pack_start (GTK_BOX (vbox_slide_motion), hbox_stop_points, TRUE, FALSE, 0);
	stop_points_label = gtk_label_new(_("Stop Point:"));
	gtk_box_pack_start (GTK_BOX (hbox_stop_points), stop_points_label, TRUE, TRUE, 0);
	gtk_label_set_xalign(GTK_LABEL(stop_points_label), 0.0);
	gtk_label_set_yalign(GTK_LABEL(stop_points_label), 0.5);

	img_struct->ken_left = gtk_button_new();
	g_signal_connect( G_OBJECT( img_struct->ken_left ), "clicked",
					  G_CALLBACK( img_goto_prev_point ), img_struct );
	gtk_box_pack_start (GTK_BOX (hbox_stop_points), img_struct->ken_left, FALSE, TRUE, 0);
	image_buttons = gtk_image_new_from_icon_name ("go-previous", GTK_ICON_SIZE_MENU);
	gtk_button_set_image(GTK_BUTTON(img_struct->ken_left), image_buttons);

	img_struct->ken_entry = gtk_entry_new();
	gtk_entry_set_max_length(img_struct->ken_entry, 2);
	gtk_entry_set_width_chars(GTK_ENTRY (img_struct->ken_entry), 4);
	{
		GObject *object = G_OBJECT( img_struct->ken_entry );
	
		g_signal_connect( object, "activate",
						  G_CALLBACK( img_goto_point ), img_struct );
		g_signal_connect( object, "insert-text",
						  G_CALLBACK( img_check_numeric_entry ), NULL );
	}
	gtk_box_pack_start (GTK_BOX (hbox_stop_points), img_struct->ken_entry, FALSE, TRUE, 0);
	label_of = gtk_label_new(_(" of "));
	gtk_box_pack_start (GTK_BOX (hbox_stop_points), label_of, FALSE, FALSE, 0);
	img_struct->total_stop_points_label = gtk_label_new(NULL);
	gtk_box_pack_start (GTK_BOX (hbox_stop_points), img_struct->total_stop_points_label, FALSE, FALSE, 0);

	img_struct->ken_right = gtk_button_new();
	g_signal_connect( G_OBJECT( img_struct->ken_right ), "clicked",
					  G_CALLBACK( img_goto_next_point ), img_struct );
	gtk_box_pack_start (GTK_BOX (hbox_stop_points), img_struct->ken_right, FALSE, TRUE, 0);
	image_buttons = gtk_image_new_from_icon_name ("go-next", GTK_ICON_SIZE_MENU);
	gtk_button_set_image(GTK_BUTTON(img_struct->ken_right), image_buttons);

	img_struct->ken_add = gtk_button_new();
	g_signal_connect( G_OBJECT( img_struct->ken_add ), "clicked",
					  G_CALLBACK( img_add_stop_point ), img_struct );
	gtk_box_pack_start (GTK_BOX (hbox_stop_points), img_struct->ken_add, FALSE, FALSE, 5);
	image_buttons = gtk_image_new_from_icon_name ("list-add", GTK_ICON_SIZE_BUTTON);
	gtk_button_set_image(GTK_BUTTON(img_struct->ken_add), image_buttons);
	gtk_widget_set_tooltip_text(img_struct->ken_add,_("Add Stop point"));

	hbox_time_offset = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_box_pack_start (GTK_BOX (vbox_slide_motion), hbox_time_offset, FALSE, FALSE, 0);
	time_offset_label = gtk_label_new(_("Duration:"));
	gtk_box_pack_start (GTK_BOX (hbox_time_offset), time_offset_label, TRUE, TRUE, 0);
	gtk_label_set_xalign(GTK_LABEL(time_offset_label), 0.0);
	gtk_label_set_yalign(GTK_LABEL(time_offset_label), 0.5);
	img_struct->ken_duration = gtk_spin_button_new_with_range (1, 60, 1);
	gtk_widget_set_size_request(img_struct->ken_duration, 50, -1);
	gtk_entry_set_max_length(img_struct->ken_duration, 2);
	gtk_box_pack_start (GTK_BOX (hbox_time_offset), img_struct->ken_duration, FALSE, FALSE, 0);
	gtk_spin_button_set_numeric(GTK_SPIN_BUTTON (img_struct->ken_duration),TRUE);
	g_signal_connect( G_OBJECT( img_struct->ken_duration ), "value-changed",
					  G_CALLBACK( img_update_stop_point ), img_struct );
	
	img_struct->ken_remove = gtk_button_new();
	g_signal_connect( G_OBJECT( img_struct->ken_remove ), "clicked",
					  G_CALLBACK( img_delete_stop_point ), img_struct );
	gtk_box_pack_start (GTK_BOX (hbox_time_offset), img_struct->ken_remove, FALSE, FALSE, 5);
	image_buttons = gtk_image_new_from_icon_name ("list-remove", GTK_ICON_SIZE_BUTTON);
	gtk_button_set_image(GTK_BUTTON(img_struct->ken_remove), image_buttons);
	gtk_widget_set_tooltip_text(img_struct->ken_remove,_("Remove Stop point"));

	GtkWidget *hbox_zoom = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	gtk_box_pack_start (GTK_BOX (vbox_slide_motion), hbox_zoom, FALSE, FALSE, 0);

	GtkWidget *label = gtk_label_new(_("Zoom: "));
	gtk_label_set_xalign(GTK_LABEL(label), 0.0);
	gtk_label_set_yalign(GTK_LABEL(label), 0.5);
	gtk_box_pack_start (GTK_BOX (hbox_zoom), label, FALSE, TRUE, 0);

	img_struct->ken_zoom = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL,
							1, 30,
							0.10000000000000001);
	gtk_scale_set_value_pos (GTK_SCALE(img_struct->ken_zoom), GTK_POS_LEFT);
	gtk_box_pack_start (GTK_BOX (hbox_zoom), img_struct->ken_zoom, TRUE, TRUE, 0);
	g_signal_connect( G_OBJECT( img_struct->ken_zoom ), "value-changed",
					  G_CALLBACK( img_ken_burns_zoom_changed ), img_struct );
	
	/* Template frame: news post, quote, lower third, title card... */
	{
		GtkWidget *tplframe = img_section_new ();
		GtkWidget *tpllabel = gtk_label_new (_("<b>Template</b>"));
		GtkWidget *tplbox = img_template_panel_new (img_struct);

		gtk_expander_set_expanded (GTK_EXPANDER (tplframe), TRUE);
		gtk_box_pack_start (GTK_BOX (vbox_frames), tplframe, FALSE, FALSE, 0);
		gtk_expander_set_label_widget (GTK_EXPANDER (tplframe), tpllabel);
		gtk_label_set_use_markup (GTK_LABEL (tpllabel), TRUE);
		gtk_widget_set_margin_start(tpllabel, 2);
		gtk_widget_set_margin_top(tpllabel, 2);
		gtk_widget_set_margin_start(tplbox, 5);
		gtk_widget_set_margin_end(tplbox, 5);
		gtk_widget_set_margin_top(tplbox, 5);
		gtk_widget_set_margin_bottom(tplbox, 5);
		gtk_container_add (GTK_CONTAINER (tplframe), tplbox);
		/* Right below "Slide Settings", where people look first */
		gtk_box_reorder_child_after (GTK_BOX (vbox_frames), tplframe, frame1);
	}

	/* Video clip frame: only visible when a clip slide is selected */
	{
		GtkWidget *vframe = img_section_new ();
		GtkWidget *vlabel = gtk_label_new (_("<b>Video clip</b>"));
		GtkWidget *vbox_clip = img_video_panel_new (img_struct);

		gtk_expander_set_expanded (GTK_EXPANDER (vframe), TRUE);
		gtk_box_pack_start (GTK_BOX (vbox_frames), vframe, FALSE, FALSE, 0);
		gtk_expander_set_label_widget (GTK_EXPANDER (vframe), vlabel);
		gtk_label_set_use_markup (GTK_LABEL (vlabel), TRUE);
		gtk_widget_set_margin_start(vlabel, 2);
		gtk_widget_set_margin_top(vlabel, 2);
		gtk_widget_set_margin_start(vbox_clip, 5);
		gtk_widget_set_margin_end(vbox_clip, 5);
		gtk_widget_set_margin_top(vbox_clip, 5);
		gtk_widget_set_margin_bottom(vbox_clip, 5);
		gtk_container_add (GTK_CONTAINER (vframe), vbox_clip);
		gtk_box_reorder_child_after (GTK_BOX (vbox_frames), vframe, frame1);
		gtk_widget_set_visible (vframe, FALSE);
		img_video_section = vframe;
	}

	/* Background blur frame: picture slides only */
	{
		GtkWidget *bframe = img_section_new ();
		GtkWidget *blabel = gtk_label_new (_("<b>Background blur</b>"));
		GtkWidget *bbox = img_blur_panel_new (img_struct);

		gtk_expander_set_expanded (GTK_EXPANDER (bframe), TRUE);
		gtk_box_pack_start (GTK_BOX (vbox_frames), bframe, FALSE, FALSE, 0);
		gtk_expander_set_label_widget (GTK_EXPANDER (bframe), blabel);
		gtk_label_set_use_markup (GTK_LABEL (blabel), TRUE);
		gtk_widget_set_margin_start(blabel, 2);
		gtk_widget_set_margin_top(blabel, 2);
		gtk_widget_set_margin_start(bbox, 5);
		gtk_widget_set_margin_end(bbox, 5);
		gtk_widget_set_margin_top(bbox, 5);
		gtk_widget_set_margin_bottom(bbox, 5);
		gtk_container_add (GTK_CONTAINER (bframe), bbox);
		gtk_box_reorder_child_after (GTK_BOX (vbox_frames), bframe, frame1);
		gtk_widget_set_visible (bframe, FALSE);
		img_blur_section = bframe;
	}

	/* Slide text frame */
	frame4 = img_section_new ();
	gtk_box_pack_start (GTK_BOX (vbox_frames), frame4, FALSE, FALSE, 0);

	frame_label = gtk_label_new (_("<b>Slide Text</b>"));
	gtk_expander_set_label_widget (GTK_EXPANDER (frame4), frame_label);
	gtk_label_set_use_markup (GTK_LABEL (frame_label), TRUE);
	gtk_widget_set_margin_start(frame_label, 2);
	gtk_widget_set_margin_top(frame_label, 2);

	vbox_slide_caption = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	gtk_container_add(GTK_CONTAINER(frame4), vbox_slide_caption);
	gtk_widget_set_halign(GTK_WIDGET(vbox_slide_caption), GTK_ALIGN_FILL);
	gtk_widget_set_margin_top(GTK_WIDGET(vbox_slide_caption), 5);
	gtk_widget_set_margin_bottom(GTK_WIDGET(vbox_slide_caption), 5);
	gtk_widget_set_margin_start(GTK_WIDGET(vbox_slide_caption), 5);
	gtk_widget_set_margin_end(GTK_WIDGET(vbox_slide_caption), 5);

	a_hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
	gtk_box_pack_start (GTK_BOX (vbox_slide_caption), a_hbox, FALSE, FALSE, 0);

	img_struct->sub_color = gtk_color_button_new();
	gtk_color_button_set_use_alpha( GTK_COLOR_BUTTON( img_struct->sub_color ), TRUE );
	g_signal_connect( G_OBJECT( img_struct->sub_color ), "color-set",
					  G_CALLBACK( img_font_color_changed ), img_struct );
	gtk_box_pack_start( GTK_BOX( a_hbox ), img_struct->sub_color, FALSE, FALSE, 0 );
    gtk_widget_set_tooltip_text(img_struct->sub_color, _("Font color"));

	img_struct->sub_brdr_color = gtk_color_button_new();
    gtk_color_button_set_use_alpha( GTK_COLOR_BUTTON( img_struct->sub_brdr_color ), TRUE );
    g_signal_connect( G_OBJECT( img_struct->sub_brdr_color ), "color-set",
                      G_CALLBACK( img_font_brdr_color_changed ), img_struct );
    gtk_box_pack_start( GTK_BOX( a_hbox ), img_struct->sub_brdr_color, FALSE, FALSE, 0 );
    gtk_widget_set_tooltip_text(img_struct->sub_brdr_color, _("Font border color. If the opacity value is set to 0, Photeko will not render any border"));

	img_struct->sub_bgcolor = gtk_color_button_new();
	gtk_color_button_set_use_alpha( GTK_COLOR_BUTTON( img_struct->sub_bgcolor ), TRUE );
	gtk_color_button_set_alpha(GTK_COLOR_BUTTON( img_struct->sub_bgcolor ), 0);
    g_signal_connect( G_OBJECT( img_struct->sub_bgcolor ), "color-set",
                      G_CALLBACK( img_font_bg_color_changed ), img_struct );
    gtk_box_pack_start( GTK_BOX( a_hbox ), img_struct->sub_bgcolor, FALSE, FALSE, 0 );
	gtk_widget_set_tooltip_text(img_struct->sub_bgcolor, _("Font background color"));

	img_struct->bold_style = gtk_button_new();
	g_signal_connect( G_OBJECT( img_struct->bold_style ), "clicked",
					  G_CALLBACK( img_subtitle_style_changed ), img_struct );
	gtk_box_pack_start (GTK_BOX (a_hbox), img_struct->bold_style, FALSE, FALSE, 0);
	image_buttons = gtk_image_new_from_icon_name ("format-text-bold", GTK_ICON_SIZE_BUTTON);
	gtk_button_set_image(GTK_BUTTON(img_struct->bold_style), image_buttons);

	img_struct->italic_style = gtk_button_new();
	g_signal_connect( G_OBJECT( img_struct->italic_style ), "clicked",
					  G_CALLBACK( img_subtitle_style_changed ), img_struct );
	gtk_box_pack_start (GTK_BOX (a_hbox), img_struct->italic_style, FALSE, FALSE, 0);
	image_buttons = gtk_image_new_from_icon_name ("format-text-italic", GTK_ICON_SIZE_BUTTON);
	gtk_button_set_image(GTK_BUTTON(img_struct->italic_style), image_buttons);

	img_struct->underline_style = gtk_button_new();
	g_signal_connect( G_OBJECT( img_struct->underline_style ), "clicked",
					  G_CALLBACK( img_subtitle_style_changed ), img_struct );
	gtk_box_pack_start (GTK_BOX (a_hbox), img_struct->underline_style, FALSE, FALSE, 0);
	image_buttons = gtk_image_new_from_icon_name ("format-text-underline", GTK_ICON_SIZE_BUTTON);
	gtk_button_set_image(GTK_BUTTON(img_struct->underline_style), image_buttons);
	
	img_struct->clear_formatting = gtk_button_new();
	g_signal_connect( G_OBJECT( img_struct->clear_formatting ), "clicked",
					  G_CALLBACK( img_subtitle_style_changed ), img_struct );
	gtk_box_pack_start (GTK_BOX (a_hbox), img_struct->clear_formatting, FALSE, FALSE, 0);
	image_buttons = gtk_image_new_from_icon_name ("edit-clear", GTK_ICON_SIZE_BUTTON);
	gtk_button_set_image(GTK_BUTTON(img_struct->clear_formatting), image_buttons);
	gtk_widget_set_tooltip_text(img_struct->clear_formatting, _("Remove formatting"));

	img_struct->left_justify = gtk_button_new();
	g_signal_connect( G_OBJECT( img_struct->left_justify ), "clicked",
					  G_CALLBACK( img_set_slide_text_align ), img_struct );
	gtk_box_pack_start (GTK_BOX (a_hbox), img_struct->left_justify, FALSE, FALSE, 0);
	image_buttons = gtk_image_new_from_icon_name ("format-justify-left", GTK_ICON_SIZE_BUTTON);
	gtk_button_set_image(GTK_BUTTON(img_struct->left_justify), image_buttons);
	gtk_widget_set_tooltip_text(img_struct->left_justify, _("Align left"));

	img_struct->fill_justify = gtk_button_new();
	g_signal_connect( G_OBJECT( img_struct->fill_justify ), "clicked",
					  G_CALLBACK( img_set_slide_text_align ), img_struct );
	gtk_box_pack_start (GTK_BOX (a_hbox), img_struct->fill_justify, FALSE, FALSE, 0);
	image_buttons = gtk_image_new_from_icon_name ("format-justify-center", GTK_ICON_SIZE_BUTTON);
	gtk_button_set_image(GTK_BUTTON(img_struct->fill_justify), image_buttons);
	gtk_widget_set_tooltip_text(img_struct->fill_justify, _("Align center"));

	img_struct->right_justify = gtk_button_new();
	g_signal_connect( G_OBJECT( img_struct->right_justify ), "clicked",
					  G_CALLBACK( img_set_slide_text_align ), img_struct );
	gtk_box_pack_start (GTK_BOX (a_hbox), img_struct->right_justify, FALSE, FALSE, 0);
	image_buttons = gtk_image_new_from_icon_name ("format-justify-right", GTK_ICON_SIZE_BUTTON);
	gtk_button_set_image(GTK_BUTTON(img_struct->right_justify), image_buttons);
	gtk_widget_set_tooltip_text(img_struct->right_justify, _("Align right"));

	hbox_textview = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
	gtk_box_pack_start (GTK_BOX (vbox_slide_caption), hbox_textview, FALSE, FALSE, 0);
	
	img_struct->sub_textview = gtk_text_view_new();
	gtk_text_view_set_accepts_tab(GTK_TEXT_VIEW(img_struct->sub_textview), FALSE);
	img_struct->slide_text_buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(img_struct->sub_textview));
	g_signal_connect( G_OBJECT( img_struct->slide_text_buffer ), "changed",
					  G_CALLBACK( img_queue_subtitle_update ), img_struct );
	/* Let's connect the focus-in and focus-out events to prevent the
	 * DEL key when pressed inside the textview delete the selected slide */
	{
		GtkEventController *focus = gtk_event_controller_focus_new();

		g_signal_connect( focus, "enter", G_CALLBACK( img_sub_textview_focus_in ), img_struct );
		g_signal_connect( focus, "leave", G_CALLBACK( img_sub_textview_focus_out ), img_struct );
		gtk_widget_add_controller( img_struct->sub_textview, focus );
	}
	img_struct->scrolled_win = gtk_scrolled_window_new(NULL, NULL);
	g_object_set (G_OBJECT (img_struct->scrolled_win),"hscrollbar-policy",GTK_POLICY_AUTOMATIC,"vscrollbar-policy",GTK_POLICY_AUTOMATIC,"has-frame",TRUE,NULL);
	gtk_container_add(GTK_CONTAINER (img_struct->scrolled_win), img_struct->sub_textview);
	gtk_box_pack_start (GTK_BOX (hbox_textview), img_struct->scrolled_win, TRUE, TRUE, 0);
	gtk_widget_set_size_request(img_struct->scrolled_win, -1, 70);

	text_animation_hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_box_pack_start( GTK_BOX( vbox_slide_caption ), text_animation_hbox, FALSE, FALSE, 0 );

	img_struct->sub_font = gtk_font_button_new();
	g_signal_connect( G_OBJECT( img_struct->sub_font ), "font-set",
					  G_CALLBACK( img_text_font_set ), img_struct );
	gtk_box_pack_start (GTK_BOX (text_animation_hbox), img_struct->sub_font, TRUE, TRUE, 0);
	gtk_widget_set_tooltip_text(img_struct->sub_font, _("Click to choose the font"));

	pixbuf = gtk_icon_theme_load_icon(icon_theme,"image", 20, 0, NULL);
	tmp_image = gtk_image_new_from_pixbuf(pixbuf);
	if (pixbuf) g_object_unref(pixbuf);

	img_struct->pattern_image = GTK_WIDGET (gtk_tool_button_new (tmp_image,""));
	gtk_box_pack_start (GTK_BOX (text_animation_hbox), img_struct->pattern_image, FALSE, FALSE, 0);
	gtk_widget_set_tooltip_text(img_struct->pattern_image, _("Click to choose the text pattern") );
	g_signal_connect (	G_OBJECT (img_struct->pattern_image), "clicked", G_CALLBACK (img_pattern_clicked), img_struct);
   
	gtk_widget_set_size_request(img_struct->sub_color, 35, -1);
	gtk_widget_set_size_request(img_struct->sub_brdr_color, 35, -1);
	gtk_widget_set_size_request(img_struct->sub_bgcolor, 35, -1);
	
	a_hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_box_pack_start (GTK_BOX (vbox_slide_caption), a_hbox, FALSE, FALSE, 0);
	
	img_struct->border_top = gtk_check_button_new_with_mnemonic(_("Top Border"));
	gtk_box_pack_start( GTK_BOX( a_hbox ), img_struct->border_top, TRUE, TRUE, 0 );
	g_signal_connect (img_struct->border_top, "toggled", G_CALLBACK (img_subtitle_top_border_toggled), img_struct);

	img_struct->border_bottom = gtk_check_button_new_with_mnemonic(_("Bottom Border"));
	gtk_box_pack_start( GTK_BOX( a_hbox ), img_struct->border_bottom, TRUE, TRUE, 0 );
	g_signal_connect (img_struct->border_bottom, "toggled", G_CALLBACK (img_subtitle_bottom_border_toggled), img_struct);

	img_struct->sub_border_width = gtk_spin_button_new_with_range (1, 10, 1);
	gtk_spin_button_set_numeric(GTK_SPIN_BUTTON (img_struct->sub_border_width),TRUE);
	gtk_box_pack_start( GTK_BOX( a_hbox ), img_struct->sub_border_width, FALSE, FALSE, 0 );
	gtk_widget_set_size_request(img_struct->sub_border_width, 50, -1);
	gtk_entry_set_max_length(img_struct->sub_border_width, 2);
	gtk_widget_set_tooltip_text(img_struct->sub_border_width, _("Border width") );
	g_signal_connect( G_OBJECT( img_struct->sub_border_width ), "value-changed", G_CALLBACK( img_sub_border_width_changed ), img_struct );

	img_struct->sub_border_color = gtk_color_button_new();
	g_signal_connect( G_OBJECT( img_struct->sub_border_color ), "color-set", G_CALLBACK( img_sub_border_color_changed ), img_struct );
    gtk_box_pack_start( GTK_BOX( a_hbox ), img_struct->sub_border_color, FALSE, FALSE, 0 );
	gtk_widget_set_tooltip_text(img_struct->sub_border_color, _("Border color"));
	gtk_widget_set_size_request(img_struct->sub_border_color, 35, -1);

	a_hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_box_pack_start (GTK_BOX (vbox_slide_caption), a_hbox, FALSE, FALSE, 0);
	a_label = gtk_label_new(_("Animation:"));
	gtk_label_set_xalign(GTK_LABEL(a_label), 0.0);
	gtk_label_set_yalign(GTK_LABEL(a_label), 0.5);
	gtk_box_pack_start (GTK_BOX (a_hbox), a_label, TRUE, TRUE, 0);
	img_struct->sub_anim = img_create_subtitle_animation_combo();
	gtk_combo_box_set_active(GTK_COMBO_BOX(img_struct->sub_anim), 0);
	g_signal_connect( G_OBJECT( img_struct->sub_anim ), "changed",
					  G_CALLBACK( img_text_anim_set ), img_struct );
	gtk_box_pack_start (GTK_BOX (a_hbox), img_struct->sub_anim, FALSE, FALSE, 0);

	a_hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_box_pack_start (GTK_BOX (vbox_slide_caption), a_hbox, FALSE, FALSE, 0);

	a_label = gtk_label_new( _("Animation Speed:") );
	gtk_label_set_xalign(GTK_LABEL(a_label), 0);
	gtk_label_set_yalign(GTK_LABEL(a_label), 0.5);
	gtk_box_pack_start( GTK_BOX( a_hbox ), a_label, TRUE, TRUE, 0 );

	img_struct->sub_anim_duration = gtk_spin_button_new_with_range (1, 60, 1);
	gtk_spin_button_set_numeric(GTK_SPIN_BUTTON (img_struct->sub_anim_duration),TRUE);
	gtk_box_pack_start( GTK_BOX( a_hbox ), img_struct->sub_anim_duration,
						FALSE, FALSE, 0 );
	gtk_widget_set_size_request(img_struct->sub_anim_duration, 50, -1);
	gtk_entry_set_max_length(img_struct->sub_anim_duration, 2);
	
	gtk_widget_set_sensitive( img_struct->sub_anim_duration, FALSE );
	g_signal_connect( G_OBJECT( img_struct->sub_anim_duration ), "value-changed",
					  G_CALLBACK( img_combo_box_anim_speed_changed ), img_struct );

	frame4 = img_section_new ();
	gtk_box_pack_start (GTK_BOX (vbox_frames), frame4, FALSE, FALSE, 0);

	vbox_slide_position = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	gtk_container_add (GTK_CONTAINER (frame4), vbox_slide_position);
	gtk_widget_set_halign(GTK_WIDGET(vbox_slide_position), GTK_ALIGN_FILL);
	gtk_widget_set_margin_top(GTK_WIDGET(vbox_slide_position), 5);
	gtk_widget_set_margin_bottom(GTK_WIDGET(vbox_slide_position), 5);
	gtk_widget_set_margin_start(GTK_WIDGET(vbox_slide_position), 5);
	gtk_widget_set_margin_end(GTK_WIDGET(vbox_slide_position), 5);

	gtk_expander_set_expanded (GTK_EXPANDER (frame4), FALSE);
	frame_label = gtk_label_new (_("<b>Slide Text Position</b>"));
	gtk_expander_set_label_widget (GTK_EXPANDER (frame4), frame_label);
	gtk_label_set_use_markup (GTK_LABEL (frame_label), TRUE);
	gtk_widget_set_margin_start(frame_label, 2);
	gtk_widget_set_margin_top(frame_label, 2);

	table = gtk_table_new (3, 3, FALSE);
	gtk_box_pack_start (GTK_BOX (vbox_slide_position), table, TRUE, TRUE, 0);
	gtk_table_set_row_spacings (GTK_TABLE (table), 4);
	gtk_table_set_col_spacings (GTK_TABLE (table), 4);

	label = gtk_label_new(_("Horizontal Position: "));
	gtk_label_set_xalign(GTK_LABEL(label), 0.0);
	gtk_label_set_yalign(GTK_LABEL(label), 0.5);
	gtk_table_attach (GTK_TABLE (table), label, 0, 1, 0, 1, GTK_FILL, GTK_FILL, 0, 0);

	img_struct->sub_posX_adj = (GtkAdjustment *) gtk_adjustment_new( 1.0, 1, (gdouble)img_struct->video_size[0], 1.0, 1.0, 0.0 );
	img_struct->sub_posX = gtk_scale_new(GTK_ORIENTATION_HORIZONTAL,
					     img_struct->sub_posX_adj);
	gtk_table_attach (GTK_TABLE (table), img_struct->sub_posX, 1, 2, 0, 1, GTK_EXPAND | GTK_FILL, GTK_FILL, 0, 0);
	gtk_scale_set_draw_value( GTK_SCALE(img_struct->sub_posX), FALSE);
	g_signal_connect( G_OBJECT( img_struct->sub_posX ), "value-changed",
					  G_CALLBACK( img_text_pos_changed ), img_struct );

	img_struct->x_justify = gtk_button_new();
	g_signal_connect( G_OBJECT( img_struct->x_justify ), "clicked",
					  G_CALLBACK( img_align_text_horizontally_vertically ), img_struct );
	gtk_table_attach (GTK_TABLE (table), img_struct->x_justify, 2, 3, 0, 1, GTK_FILL, GTK_FILL, 0, 0);
	image_buttons = gtk_image_new_from_icon_name ("format-justify-center", GTK_ICON_SIZE_BUTTON);
	gtk_button_set_image(GTK_BUTTON(img_struct->x_justify), image_buttons);
	gtk_widget_set_tooltip_text(img_struct->x_justify,_("Center the text horizontally"));

	label = gtk_label_new(_("Vertical Position: "));
	gtk_label_set_xalign(GTK_LABEL(label), 0.0);
	gtk_label_set_yalign(GTK_LABEL(label), 0.5);
	gtk_table_attach (GTK_TABLE (table), label, 0, 1, 1, 2, GTK_FILL, GTK_FILL, 0, 0);

	img_struct->sub_posY_adj = (GtkAdjustment *) gtk_adjustment_new( 1.0, 1, (gdouble)img_struct->video_size[1], 1.0, 1.0, 0.0 );
	img_struct->sub_posY = gtk_scale_new(GTK_ORIENTATION_HORIZONTAL,
					     img_struct->sub_posY_adj);
	gtk_table_attach (GTK_TABLE (table), img_struct->sub_posY, 1, 2, 1, 2, GTK_EXPAND | GTK_FILL, GTK_FILL, 0, 0);
	gtk_scale_set_draw_value( GTK_SCALE(img_struct->sub_posY), FALSE);
	g_signal_connect( G_OBJECT( img_struct->sub_posY ), "value-changed",
					  G_CALLBACK( img_text_pos_changed ), img_struct );

	img_struct->y_justify = gtk_button_new();
	g_signal_connect( G_OBJECT( img_struct->y_justify ), "clicked",
					  G_CALLBACK( img_align_text_horizontally_vertically ), img_struct );
	gtk_table_attach (GTK_TABLE (table), img_struct->y_justify, 2, 3, 1, 2, GTK_FILL, GTK_FILL, 0, 0);
	image_buttons = gtk_image_new_from_icon_name ("format-justify-center", GTK_ICON_SIZE_BUTTON);
	gtk_button_set_image(GTK_BUTTON(img_struct->y_justify), image_buttons);
	gtk_widget_set_tooltip_text(img_struct->y_justify,_("Center the text vertically"));

	label = gtk_label_new(_("Angle: "));
	gtk_label_set_xalign(GTK_LABEL(label), 0.0);
	gtk_label_set_yalign(GTK_LABEL(label), 0.5);
	gtk_table_attach (GTK_TABLE (table), label, 0, 1, 2, 3, GTK_FILL, GTK_FILL, 0, 0);

	img_struct->sub_angle = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL,
							 -90, 90, 1);
	gtk_table_attach (GTK_TABLE (table), img_struct->sub_angle, 1, 2, 2, 3, GTK_EXPAND | GTK_FILL, GTK_FILL, 0, 0);
	gtk_scale_set_draw_value( GTK_SCALE(img_struct->sub_angle), FALSE);
	g_signal_connect( G_OBJECT( img_struct->sub_angle ), "value-changed",
					  G_CALLBACK( img_text_pos_changed ), img_struct );

	img_struct->reset_angle = gtk_button_new();
	g_signal_connect( G_OBJECT( img_struct->reset_angle ), "clicked",
					  G_CALLBACK( img_align_text_horizontally_vertically ), img_struct );
	gtk_table_attach (GTK_TABLE (table), img_struct->reset_angle, 2, 3, 2, 3, GTK_FILL, GTK_FILL, 0, 0);
	image_buttons = gtk_image_new_from_icon_name ("edit-delete", GTK_ICON_SIZE_BUTTON);
	gtk_button_set_image(GTK_BUTTON(img_struct->reset_angle), image_buttons);
	gtk_widget_set_tooltip_text(img_struct->reset_angle,_("Reset the angle"));

	/* Re-organise the sections into four tabs: Transition, Motion, Text, Effects */
	{
		GtkWidget *stack = gtk_stack_new ();
		GtkWidget *switcher = gtk_stack_switcher_new ();
		GtkWidget *pg_tr = gtk_box_new (GTK_ORIENTATION_VERTICAL, 10);
		GtkWidget *pg_mo = gtk_box_new (GTK_ORIENTATION_VERTICAL, 10);
		GtkWidget *pg_tx = gtk_box_new (GTK_ORIENTATION_VERTICAL, 10);
		GtkWidget *pg_fx = gtk_box_new (GTK_ORIENTATION_VERTICAL, 10);
		GList *kids = NULL, *k;
		GtkWidget *c, *qm, *qml, *qmb, *qf, *qfl, *qfb;

		for (c = gtk_widget_get_first_child (vbox_frames); c; c = gtk_widget_get_next_sibling (c))
			kids = g_list_append (kids, c);
		for (k = kids; k; k = k->next)
		{
			const gchar *t = img_section_title (k->data);
			GtkWidget   *page = pg_tx;

			g_object_ref (k->data);
			gtk_box_remove (GTK_BOX (vbox_frames), k->data);
			if (img_title_is (t, _("<b>Transition and duration</b>")))
				page = pg_tr;
			else if (img_title_is (t, _("<b>Advanced: stop points</b>")))
				page = pg_mo;
			else if (img_title_is (t, _("<b>Background blur</b>")))
				page = pg_fx;
			if (page != pg_mo)
				img_section_lock (k->data);
			gtk_box_append (GTK_BOX (page), k->data);
			g_object_unref (k->data);
		}
		g_list_free (kids);

		/* Quick motion: presets on top of the advanced controls */
		qm = img_section_new ();
		qml = gtk_label_new (_("<b>Quick motion</b>"));
		gtk_label_set_use_markup (GTK_LABEL (qml), TRUE);
		gtk_expander_set_label_widget (GTK_EXPANDER (qm), qml);
		qmb = img_motion_panel_new (img_struct);
		gtk_widget_set_margin_top (qmb, 4);
		gtk_container_add (GTK_CONTAINER (qm), qmb);
		img_section_lock (qm);
		gtk_box_prepend (GTK_BOX (pg_mo), qm);

		/* Effects: the logo switch is one click away */
		qf = img_section_new ();
		qfl = gtk_label_new (_("<b>Logos</b>"));
		gtk_label_set_use_markup (GTK_LABEL (qfl), TRUE);
		gtk_expander_set_label_widget (GTK_EXPANDER (qf), qfl);
		qfb = gtk_box_new (GTK_ORIENTATION_VERTICAL, 8);
		gtk_box_append (GTK_BOX (qfb), img_brand_quick_panel_new (img_struct));
		gtk_box_append (GTK_BOX (qfb), gtk_separator_new (GTK_ORIENTATION_HORIZONTAL));
		gtk_box_append (GTK_BOX (qfb), img_logos_panel_new (img_struct));
		gtk_widget_set_margin_top (qfb, 4);
		gtk_container_add (GTK_CONTAINER (qf), qfb);
		img_section_lock (qf);
		gtk_box_append (GTK_BOX (pg_fx), qf);
		{
			GtkWidget *ff = img_section_new (), *ffl = gtk_label_new (_("<b>Festive effect</b>"));
			gtk_label_set_use_markup (GTK_LABEL (ffl), TRUE);
			gtk_expander_set_label_widget (GTK_EXPANDER (ff), ffl);
			gtk_container_add (GTK_CONTAINER (ff), img_festive_panel_new (img_struct));
			img_section_lock (ff);
			gtk_box_append (GTK_BOX (pg_fx), ff);
		}

		gtk_stack_add_titled (GTK_STACK (stack), pg_tr, "transition", _("Transition"));
		gtk_stack_add_titled (GTK_STACK (stack), pg_mo, "motion", _("Motion"));
		gtk_stack_add_titled (GTK_STACK (stack), pg_tx, "text", _("Text"));
		gtk_stack_add_titled (GTK_STACK (stack), pg_fx, "effects", _("Effects"));
		gtk_stack_set_transition_type (GTK_STACK (stack), GTK_STACK_TRANSITION_TYPE_CROSSFADE);
		gtk_stack_switcher_set_stack (GTK_STACK_SWITCHER (switcher), GTK_STACK (stack));
		gtk_widget_set_halign (switcher, GTK_ALIGN_FILL);
		gtk_widget_set_hexpand (switcher, TRUE);
		{
			GtkLayoutManager *lm = gtk_widget_get_layout_manager (switcher);
			if (GTK_IS_BOX_LAYOUT (lm))
				gtk_box_layout_set_homogeneous (GTK_BOX_LAYOUT (lm), TRUE);
		}
		gtk_box_append (GTK_BOX (vbox_frames), switcher);
		gtk_box_append (GTK_BOX (vbox_frames), stack);
	}

	/* Background music frame */
	audio_tab = gtk_label_new (_("Audio"));
	vbox_audio_frames = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
	gtk_container_set_border_width(GTK_CONTAINER(vbox_audio_frames), 10);
	gtk_notebook_append_page(GTK_NOTEBOOK(img_struct->notebook), vbox_audio_frames, audio_tab);

	frame3 = gtk_frame_new (NULL);
	gtk_box_pack_start (GTK_BOX (vbox_audio_frames), frame3, TRUE, TRUE, 0);
	gtk_frame_set_shadow_type (GTK_FRAME (frame3), GTK_SHADOW_OUT);

	frame_label = gtk_label_new (_("<b>Background Music</b>"));
	gtk_frame_set_label_widget (GTK_FRAME (frame3), frame_label);
	gtk_label_set_use_markup (GTK_LABEL (frame_label), TRUE);
	gtk_widget_set_margin_start(frame_label, 2);
	gtk_widget_set_margin_top(frame_label, 2);

	/* Add the liststore */
	vbox2 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
	gtk_container_add(GTK_CONTAINER(frame3), vbox2);
	gtk_widget_set_halign(GTK_WIDGET(vbox2), GTK_ALIGN_FILL);
	gtk_widget_set_margin_top(GTK_WIDGET(vbox2), 2);
	gtk_widget_set_margin_bottom(GTK_WIDGET(vbox2), 2);
	gtk_widget_set_margin_start(GTK_WIDGET(vbox2), 5);
	gtk_widget_set_margin_end(GTK_WIDGET(vbox2), 5);
	gtk_container_set_border_width (GTK_CONTAINER (vbox2), 0);
	
	scrolledwindow1 = gtk_scrolled_window_new (NULL, NULL);
	gtk_box_pack_start (GTK_BOX (vbox2), scrolledwindow1, TRUE, TRUE, 0);
	gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scrolledwindow1), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
	gtk_scrolled_window_set_shadow_type (GTK_SCROLLED_WINDOW (scrolledwindow1), GTK_SHADOW_IN);

	img_struct->music_file_liststore = gtk_list_store_new (16, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_INT, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_BOOLEAN, G_TYPE_DOUBLE, G_TYPE_DOUBLE, G_TYPE_DOUBLE, G_TYPE_DOUBLE, G_TYPE_DOUBLE, G_TYPE_DOUBLE, G_TYPE_BOOLEAN, G_TYPE_INT, G_TYPE_INT /* MUS_COL_LANE */);
	g_signal_connect (G_OBJECT (img_struct->music_file_liststore), "row-inserted",	G_CALLBACK (img_activate_remove_button_music_liststore) , img_struct);

	img_struct->music_file_treeview = gtk_tree_view_new_with_model(GTK_TREE_MODEL(img_struct->music_file_liststore));
	//selection = gtk_tree_view_get_selection(GTK_TREE_VIEW(img_struct->music_file_treeview));

	{
		GtkDropTarget *drop = gtk_drop_target_new (GDK_TYPE_FILE_LIST,
										GDK_ACTION_COPY | GDK_ACTION_MOVE | GDK_ACTION_LINK);

		g_signal_connect (drop, "drop", G_CALLBACK (img_on_drop_audio), img_struct);
		gtk_widget_add_controller (img_struct->music_file_treeview, GTK_EVENT_CONTROLLER (drop));
	}

	/* First and last three columns aren't displayed, so we
	 * only need two columns. */
	for (x = 1; x < 3; x++)
	{
		column = gtk_tree_view_column_new();
		renderer = gtk_cell_renderer_text_new();
		gtk_tree_view_column_pack_start(column, renderer, TRUE);
		gtk_tree_view_column_set_attributes(column, renderer, "text", x,
															  "foreground", 4,
															  NULL );
		gtk_tree_view_append_column (GTK_TREE_VIEW (img_struct->music_file_treeview), column);
	}

	//gtk_tree_view_set_rules_hint(GTK_TREE_VIEW(img_struct->music_file_treeview), TRUE);
	gtk_tree_view_set_headers_visible (GTK_TREE_VIEW (img_struct->music_file_treeview), FALSE);
	gtk_tree_view_set_tooltip_column( GTK_TREE_VIEW( img_struct->music_file_treeview ), 5 );
	gtk_container_add (GTK_CONTAINER (scrolledwindow1), img_struct->music_file_treeview);

	/* Add the total music labels and the buttons */
	hbox_music_label = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
	gtk_box_pack_start( GTK_BOX( vbox2 ), hbox_music_label, FALSE, FALSE, 0 );

	music_time = gtk_label_new(_("Music Duration:"));
	gtk_box_pack_start(GTK_BOX(hbox_music_label), music_time, TRUE, TRUE, 0);
	gtk_label_set_xalign(GTK_LABEL(music_time), 0);
	gtk_label_set_yalign(GTK_LABEL(music_time), 0.5);

	img_struct->music_time_data = gtk_label_new(NULL);
	gtk_box_pack_start(GTK_BOX(hbox_music_label), img_struct->music_time_data, TRUE, TRUE, 0);
	gtk_label_set_xalign(GTK_LABEL(img_struct->music_time_data), 1);
	gtk_label_set_yalign(GTK_LABEL(img_struct->music_time_data), 0.5);

	/* Add the fadeout duration and spinner */
	hbox_fadeout = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
	gtk_box_pack_start( GTK_BOX( vbox2 ), hbox_fadeout, FALSE, FALSE, 0 );

	fadeout_duration = gtk_label_new(_("Final fade-out duration:"));
	gtk_box_pack_start(GTK_BOX(hbox_fadeout), fadeout_duration, TRUE, TRUE, 0);
	gtk_label_set_xalign(GTK_LABEL(fadeout_duration), 0);
	gtk_label_set_yalign(GTK_LABEL(fadeout_duration), 0.5);

	GtkAdjustment *adj2 = (GtkAdjustment *) gtk_adjustment_new (img_struct->audio_fadeout, 0, 100, 1, 5, 0.0);
	img_struct->fadeout_duration = gtk_spin_button_new (adj2, 1.0, 0);
	g_signal_connect (G_OBJECT (img_struct->fadeout_duration),"value-changed",G_CALLBACK (img_fadeout_duration_changed),img_struct);
	gtk_box_pack_start(GTK_BOX(hbox_fadeout), img_struct->fadeout_duration, TRUE, TRUE, 0);

	{
		/* the photos share the length of the music */
		GtkWidget *fit = gtk_button_new_with_label( _("Fit the photos to the music") );
		gtk_widget_set_tooltip_text( fit, _("Gives every photo the same length so the video ends together with the music. Clips and transitions keep their length.") );
		g_signal_connect( fit, "clicked", G_CALLBACK( img_fit_photos_to_music ), img_struct );
		gtk_widget_set_margin_top( fit, 4 );
		gtk_box_pack_start( GTK_BOX( vbox2 ), fit, FALSE, FALSE, 0 );
	}

	hbox_buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
	gtk_box_set_homogeneous(GTK_BOX(hbox_buttons), TRUE);
	gtk_box_pack_start( GTK_BOX( vbox2 ), hbox_buttons, FALSE, FALSE, 0 );

	img_struct->play_audio_button = gtk_button_new();
	gtk_widget_set_sensitive(img_struct->play_audio_button, FALSE);
	gtk_box_pack_start(GTK_BOX(hbox_buttons), img_struct->play_audio_button, FALSE, TRUE, 0);
	image_buttons = gtk_image_new_from_icon_name ("media-playback-start", GTK_ICON_SIZE_MENU);
	gtk_container_add (GTK_CONTAINER (img_struct->play_audio_button), image_buttons);
	gtk_widget_set_tooltip_text(img_struct->play_audio_button, _("Play the selected file"));
	g_signal_connect ( (gpointer) img_struct->play_audio_button, "clicked", G_CALLBACK (img_play_stop_selected_file), img_struct);

	img_struct->remove_audio_button = gtk_button_new();
	gtk_widget_set_sensitive(img_struct->remove_audio_button, FALSE);
	gtk_box_pack_start(GTK_BOX(hbox_buttons), img_struct->remove_audio_button, FALSE, TRUE, 0);
	image_buttons = gtk_image_new_from_icon_name ("edit-delete", GTK_ICON_SIZE_MENU);
	gtk_container_add (GTK_CONTAINER (img_struct->remove_audio_button), image_buttons);
	gtk_widget_set_tooltip_text(img_struct->remove_audio_button, _("Delete the selected file"));
	g_signal_connect ( (gpointer) img_struct->remove_audio_button, "clicked", G_CALLBACK (img_remove_audio_files), img_struct);

	move_up_button = gtk_button_new();
	gtk_box_pack_start(GTK_BOX(hbox_buttons), move_up_button, FALSE, TRUE, 0);
	image_buttons = gtk_image_new_from_icon_name ("go-up", GTK_ICON_SIZE_MENU);
	gtk_container_add (GTK_CONTAINER (move_up_button), image_buttons);
	gtk_widget_set_tooltip_text(move_up_button, _("Move the selected file up"));
	g_signal_connect( G_OBJECT( move_up_button ), "clicked", G_CALLBACK( img_move_audio_up ), img_struct );

	move_down_button = gtk_button_new();
	gtk_box_pack_start(GTK_BOX(hbox_buttons), move_down_button, FALSE, TRUE, 0);
	image_buttons = gtk_image_new_from_icon_name ("go-down", GTK_ICON_SIZE_MENU);
	gtk_container_add (GTK_CONTAINER (move_down_button), image_buttons);
	gtk_widget_set_tooltip_text(move_down_button, _("Move the selected file down"));
	g_signal_connect( G_OBJECT( move_down_button ), "clicked", G_CALLBACK( img_move_audio_down ), img_struct );
	
	clear_button = gtk_button_new();
	gtk_box_pack_start(GTK_BOX(hbox_buttons), clear_button, FALSE, TRUE, 0);
	image_buttons = gtk_image_new_from_icon_name ("edit-clear", GTK_ICON_SIZE_MENU);
	gtk_container_add (GTK_CONTAINER (clear_button), image_buttons);
	gtk_widget_set_tooltip_text(clear_button, _("Clear all files"));
	g_signal_connect ( (gpointer) clear_button, "clicked", G_CALLBACK (img_clear_audio_files), img_struct);

    /* End of Background music frame */
    
    /* Begin of Message tab */
    img_struct->message_label = gtk_label_new (_("Messages"));
    message_scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(message_scroll),
                                   GTK_POLICY_AUTOMATIC,
                                   GTK_POLICY_AUTOMATIC);
    img_struct->message_page = gtk_notebook_append_page(GTK_NOTEBOOK(img_struct->notebook),
                             message_scroll,
                             img_struct->message_label);

	/* Media: the photos, videos and music of the project, outside the timeline */
	{
		GtkWidget *media_tab = gtk_label_new (_("Media"));
		gtk_notebook_insert_page (GTK_NOTEBOOK (img_struct->notebook), img_media_panel (img_struct), media_tab, 0);
		img_struct->message_page++;
	}

    message_view = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(message_view), FALSE);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(message_view), GTK_WRAP_WORD);
    gtk_container_add(GTK_CONTAINER(message_scroll), message_view);
    img_struct->message_buffer = gtk_text_view_get_buffer (GTK_TEXT_VIEW (message_view));
    g_signal_connect( (gpointer) img_struct->notebook, "switch_page",
                      G_CALLBACK (img_notebook_switch_page), img_struct);
    /* End of Message tab */

	/* Create the bottom slides thumbnail model */
	img_struct->thumbnail_model = gtk_list_store_new( 4,
                                                      GDK_TYPE_PIXBUF,  /* thumbnail */
                                                      G_TYPE_POINTER,   /* slide_info */
													  GDK_TYPE_PIXBUF,  /* transition thumbnail */
													  G_TYPE_BOOLEAN ); /* presence of a subtitle */

	/* Create overview mode widgets */
	/* FIXME: A lot of duplicate code here!! */
	{
		GtkWidget       *icon,
						*swindow;
		GtkCellRenderer *cell;
		gchar           *path;
		GdkPixbuf       *text;

		swindow = gtk_scrolled_window_new( NULL, NULL );
		gtk_scrolled_window_set_policy( GTK_SCROLLED_WINDOW( swindow ),
										GTK_POLICY_AUTOMATIC,
										GTK_POLICY_AUTOMATIC );
		gtk_box_pack_start( GTK_BOX( modes_vbox ), swindow, TRUE, TRUE, 0 );
		img_struct->over_root = swindow;

		icon = gtk_icon_view_new_with_model(
					GTK_TREE_MODEL( img_struct->thumbnail_model ) );
		gtk_icon_view_set_selection_mode( GTK_ICON_VIEW( icon ),
										  GTK_SELECTION_MULTIPLE );
		gtk_icon_view_set_item_orientation( GTK_ICON_VIEW( icon ),
									   GTK_ORIENTATION_HORIZONTAL );
		gtk_icon_view_set_column_spacing( GTK_ICON_VIEW( icon ), 0 );
		gtk_icon_view_set_row_spacing( GTK_ICON_VIEW( icon ), 0 );
		img_struct->over_icon = icon;
		img_struct->active_icon = icon;
		g_signal_connect( G_OBJECT( icon ), "selection-changed",
						  G_CALLBACK( img_iconview_selection_changed ),
						  img_struct );
		g_signal_connect( G_OBJECT( icon ), "select-all",
						  G_CALLBACK( img_iconview_selection_changed ),
						  img_struct );
		{
			GtkGesture *press = gtk_gesture_click_new();

			gtk_event_controller_set_propagation_phase( GTK_EVENT_CONTROLLER( press ), GTK_PHASE_CAPTURE );
			g_signal_connect( press, "pressed",
							  G_CALLBACK( img_iconview_selection_button_press ), img_struct );
			gtk_widget_add_controller( icon, GTK_EVENT_CONTROLLER( press ) );
		}
		gtk_container_add( GTK_CONTAINER( swindow ), icon );

		cell = img_cell_renderer_pixbuf_new();
		gtk_cell_layout_pack_start( GTK_CELL_LAYOUT( icon ), cell, FALSE );
		img_struct->over_cell = G_OBJECT( cell );

#if PLUGINS_INSTALLED
		path = g_strconcat( DATADIR,
							"/photeko/pixmaps/photeko-text.png",
							NULL );
#else
		path = g_strdup( "pixmaps/photeko-text.png" );
#endif
		text = gdk_pixbuf_new_from_file( path, NULL );
		g_free( path );
		g_object_set( G_OBJECT( cell ), "ypad", 2,
										"text-ico", text,
										NULL );
		g_object_unref( G_OBJECT( text ) );
		gtk_cell_layout_set_attributes( GTK_CELL_LAYOUT( icon ), cell,
										"pixbuf", 0,
										"transition", 2,
										"has-text", 3,
										NULL );
		gtk_icon_view_set_reorderable( GTK_ICON_VIEW( icon ), TRUE );
	}

	/* Add wrapper for DnD */
	eventbox = gtk_box_new( GTK_ORIENTATION_VERTICAL, 0 );
	img_struct->thum_root = eventbox;
	{
		GtkDropTarget *drop = gtk_drop_target_new( GDK_TYPE_FILE_LIST,
										GDK_ACTION_COPY | GDK_ACTION_MOVE | GDK_ACTION_LINK );

		g_signal_connect( drop, "drop", G_CALLBACK( img_on_drop_files ), img_struct );
		gtk_widget_add_controller( eventbox, GTK_EVENT_CONTROLLER( drop ) );
	}
	gtk_paned_set_end_child( GTK_PANED( vpaned ), eventbox );
	gtk_paned_set_resize_end_child( GTK_PANED( vpaned ), FALSE );
	gtk_paned_set_shrink_end_child( GTK_PANED( vpaned ), FALSE );
	gtk_paned_set_wide_handle( GTK_PANED( vpaned ), TRUE );
	img_timeline_set_divider( vpaned );

	/* Create the thumbnail viewer */
	img_struct->thumb_scrolledwindow = gtk_scrolled_window_new (NULL, NULL);
	gtk_widget_set_size_request( img_struct->thumb_scrolledwindow, -1, 85 );
	{
		GtkEventController *scroll = gtk_event_controller_scroll_new(
				GTK_EVENT_CONTROLLER_SCROLL_BOTH_AXES );

		gtk_event_controller_set_propagation_phase( scroll, GTK_PHASE_CAPTURE );
		g_signal_connect( scroll, "scroll", G_CALLBACK( img_scroll_thumb ), img_struct );
		gtk_widget_add_controller( img_struct->thumb_scrolledwindow, scroll );
	}
	gtk_container_add( GTK_CONTAINER( eventbox ), img_struct->thumb_scrolledwindow );
	gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (img_struct->thumb_scrolledwindow), GTK_POLICY_AUTOMATIC, GTK_POLICY_NEVER);
	gtk_scrolled_window_set_shadow_type (GTK_SCROLLED_WINDOW (img_struct->thumb_scrolledwindow), GTK_SHADOW_IN);

	img_struct->thumbnail_iconview = gtk_icon_view_new_with_model(GTK_TREE_MODEL (img_struct->thumbnail_model));
	gtk_container_add( GTK_CONTAINER( img_struct->thumb_scrolledwindow ), img_struct->thumbnail_iconview );
	img_timeline_attach( img_struct, eventbox, img_struct->thumb_scrolledwindow );

	/* Create the cell layout */
	pixbuf_cell = img_cell_renderer_pixbuf_new();
	gtk_cell_layout_pack_start (GTK_CELL_LAYOUT (img_struct->thumbnail_iconview), pixbuf_cell, FALSE);
	{
		gchar     *path;
		GdkPixbuf *text;

#if PLUGINS_INSTALLED
		path = g_strconcat( DATADIR,
							"/photeko/pixmaps/photeko-text.png",
							NULL );
#else
		path = g_strdup( "pixmaps/photeko-text.png" );
#endif
		text = gdk_pixbuf_new_from_file( path, NULL );
		g_free( path );
		g_object_set( G_OBJECT( pixbuf_cell ), "width", 115,
											   "ypad", 2,
											   "text-ico", text,
											   NULL );
		g_object_unref( G_OBJECT( text ) );
	}
	gtk_cell_layout_set_attributes(
			GTK_CELL_LAYOUT( img_struct->thumbnail_iconview ), pixbuf_cell,
			"pixbuf", 0,
			"transition", 2,
			"has-text", 3,
			NULL );

	/* Set some iconview properties */
	gtk_icon_view_set_text_column( GTK_ICON_VIEW( img_struct->thumbnail_iconview ), -1 );
	gtk_icon_view_set_reorderable(GTK_ICON_VIEW (img_struct->thumbnail_iconview),TRUE);
	gtk_icon_view_set_selection_mode (GTK_ICON_VIEW (img_struct->thumbnail_iconview), GTK_SELECTION_MULTIPLE);
	gtk_icon_view_set_item_orientation (GTK_ICON_VIEW (img_struct->thumbnail_iconview), GTK_ORIENTATION_HORIZONTAL);
	gtk_icon_view_set_column_spacing (GTK_ICON_VIEW (img_struct->thumbnail_iconview),0);
	gtk_icon_view_set_row_spacing (GTK_ICON_VIEW (img_struct->thumbnail_iconview),0);
	gtk_icon_view_set_item_padding (GTK_ICON_VIEW (img_struct->thumbnail_iconview), 0);

	g_signal_connect (G_OBJECT (img_struct->thumbnail_iconview),"selection-changed",G_CALLBACK (img_iconview_selection_changed),img_struct);
	g_signal_connect (G_OBJECT (img_struct->thumbnail_iconview),"select-all",G_CALLBACK (img_iconview_selection_changed),img_struct);
	gtk_widget_show_all( eventbox );

	/* Create the status bar (GtkStatusbar is not a GtkBox in GTK 4, so it
	 * shares a horizontal box with the progress bar) */
	{
		GtkWidget *status_box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);

		img_struct->statusbar = gtk_statusbar_new ();
		gtk_widget_set_hexpand (img_struct->statusbar, TRUE);
		gtk_box_append (GTK_BOX (status_box), img_struct->statusbar);
		gtk_box_pack_start (GTK_BOX (vbox1), status_box, FALSE, TRUE, 0);
		img_struct->context_id = gtk_statusbar_get_context_id (GTK_STATUSBAR (img_struct->statusbar), "statusbar");

		/* Create the progress bar */
		img_struct->progress_bar = gtk_progress_bar_new();
		gtk_widget_set_size_request (img_struct->progress_bar, -1, 15);
		gtk_widget_set_valign (img_struct->progress_bar, GTK_ALIGN_CENTER);
		gtk_widget_set_margin_end (img_struct->progress_bar, 6);
		gtk_box_append (GTK_BOX (status_box), img_struct->progress_bar);
	}
	gtk_widget_set_size_request (img_struct->notebook, 420, -1);
	gtk_paned_set_resize_end_child (GTK_PANED (img_struct->paned), FALSE);
	gtk_paned_set_shrink_end_child (GTK_PANED (img_struct->paned), FALSE);
	gtk_paned_set_position (GTK_PANED (img_struct->paned), 840);
	gtk_widget_show_all( img_struct->paned );
	gtk_window_add_accel_group (GTK_WINDOW (img_struct->photeko_window), img_struct->accel_group);

	/* Disable all Ken Burns controls */
	img_ken_burns_update_sensitivity( img_struct, FALSE, 0 );

	/* Disable all subtitle controls */
	img_subtitle_update_sensitivity( img_struct, 0 );

	/* Load interface settings or apply default ones */
	if( ! img_load_window_settings( img_struct ) )
		img_set_window_default_settings( img_struct );

	/* Update preview frame rate */
	{
		gint index =
			( img_struct->preview_fps - PREVIEW_FPS_MIN ) / PREVIEW_FPS_STEP;
		gtk_check_menu_item_set_active(
				GTK_CHECK_MENU_ITEM( tmp_checks[index] ), TRUE );
	}
	
	/* As many distros replaced ffmpeg with avconv let's check for it */
	img_check_for_encoder(img_struct);
	img_float_bars_setup (img_struct, header_bar);
	img_preview_autofit_setup (img_struct);

	return img_struct;
}

static GtkWidget *img_load_icon_from_theme(GtkIconTheme* UNUSED(icon_theme), gchar *name, gint size) {
	GtkWidget *image = img_image_new_from_icon_name(name);

	gtk_image_set_pixel_size(GTK_IMAGE(image), size);
	return image;
}

static void img_slide_cut(GtkMenuItem* UNUSED(item), img_window_struct *img)
{
	img_clipboard_cut_copy_operation(img, IMG_CLIPBOARD_CUT);
}

static void img_slide_copy(GtkMenuItem* UNUSED(item), img_window_struct *img)
{
	img_clipboard_cut_copy_operation(img, IMG_CLIPBOARD_COPY);
}

static void img_slide_paste(GtkMenuItem* UNUSED(item), img_window_struct *img)
{
	GList *where_to_paste = NULL, *node;
	GtkTreeModel *model;
	GtkTreeIter iter, position_iter;
	GdkPixbuf *thumb, *trans;
	gboolean   has_sub;
	slide_struct *pasted_slide, *info_slide;
	gint pos;
    GtkTreeRowReference  *position_rawref;
    GList                *rowref_list = NULL;
    GtkTreePath          *path, *position_path;


	if (! img_clipboard_has_slides ())
	{
		img_message (img, FALSE, "Paste: selection is NULL\n");
		return;
	}

	model			 =	GTK_TREE_MODEL(img->thumbnail_model);
	where_to_paste	 =	gtk_icon_view_get_selected_items(GTK_ICON_VIEW(img->active_icon));
    if (where_to_paste == NULL)     /*no icon selected */
        return;
    position_rawref  =  gtk_tree_row_reference_new(model, where_to_paste->data);

    /* Build a list selected of icons to move */
    node = img->selected_paths;
    while (node)
    {
        rowref_list = g_list_append(rowref_list, gtk_tree_row_reference_new(model, node->data));
        node = node->next;
    }

	if (img->clipboard_mode == IMG_CLIPBOARD_CUT)
	{
        /* move the icons */
		node = rowref_list;
		while (node)
        {
            path = gtk_tree_row_reference_get_path(node->data);
            if (path)
            {
                if (gtk_tree_model_get_iter(model, &iter, path))
                {
                    position_path = gtk_tree_row_reference_get_path(position_rawref);
                    /* position_path can not be NULL as we only move, without delete */
                    assert (position_path != NULL);
                    gtk_tree_model_get_iter (model, &position_iter,  position_path);
                    gtk_list_store_move_after(GTK_LIST_STORE(model), &iter, &position_iter);
                    gtk_tree_path_free(position_path);
                }
                gtk_tree_path_free(path);
            }
            node = node->next;
        }
	}
	else    /* clipboard copy */
	{
        node = rowref_list;
        while (node)
		{
            path = gtk_tree_row_reference_get_path(node->data);
            if (path)
            {
                if (gtk_tree_model_get_iter(model, &iter, path))
                {
                    /* Get slide and some additional data */
                    gtk_tree_model_get_iter(model, &iter, path);
                    gtk_tree_model_get(model, &iter, 0, &thumb,
                                                    1, &info_slide,
                                                    2, &trans,
                                                    3, &has_sub,
                                                    -1);
                    if( thumb )
                        g_object_unref( G_OBJECT( thumb ) );
                    if( trans )
                        g_object_unref( G_OBJECT( trans ) );

                    /* Create new slide that is exact copy of rpevious one */
                    pasted_slide = g_slice_copy( sizeof( slide_struct ), info_slide );

                    if (pasted_slide)
                    {
                        /* Fill fields with fresh strings, since g_slice_copy cannot do
                        * that for us. */
                        pasted_slide->o_filename = g_strdup(info_slide->o_filename);
                        pasted_slide->p_filename = g_strdup(info_slide->p_filename);
                        pasted_slide->original_filename = g_strdup(info_slide->original_filename);
                        pasted_slide->resolution = g_strdup(info_slide->resolution);
                        pasted_slide->type = info_slide->type ? g_strdup(info_slide->type): NULL;
                        pasted_slide->path = g_strdup(info_slide->path);

                        /* Stop Points also need to copied by hand. */
                        if (info_slide->no_points)
                        {
                            GList *dummy_pnt = info_slide->points;
                            ImgStopPoint *point;

                            pasted_slide->points = NULL;
                            while (dummy_pnt)
                            {
                                point = g_slice_copy( sizeof( ImgStopPoint ),
                                                    dummy_pnt->data );
                                pasted_slide->points = g_list_append(pasted_slide->points, point);
                                dummy_pnt = dummy_pnt->next;
                            }
                        }

                        /* Text should be duplicated if present. Font description
                        * should also be copied!! */
                        if (info_slide->subtitle)
							memcpy(pasted_slide->subtitle, info_slide->subtitle, info_slide->subtitle_length);
                        pasted_slide->font_desc =
                                pango_font_description_copy( info_slide->font_desc );

                        position_path = gtk_tree_row_reference_get_path(position_rawref);
                        /* position_path can not be NULL as we only copy, without delete */
                        assert (position_path != NULL);
                        pos = gtk_tree_path_get_indices(position_path)[0]+1;
                        gtk_tree_path_free(position_path);

                        gtk_list_store_insert_with_values(
                                GTK_LIST_STORE( model ), &iter, pos,
                                                        0, thumb,
                                                        1, pasted_slide,
                                                        2, trans,
                                                        3, has_sub,
                                                        -1 );
                    /* Let's update the total number of slides and the label in toolbar */
                    img->slides_nr++;
                    }
                }
                gtk_tree_path_free(path);

		}
        node = node->next;

	}
    }

    /* Free rowref_list */
    GList *node1;
    for(node1 = rowref_list;node1 != NULL;node1 = node1->next) {
	gtk_tree_row_reference_free(node1->data);
    }
    g_list_free(rowref_list);
    gtk_tree_row_reference_free(position_rawref);

	/* Free the GList containing the paths of the selected slides */
	if (img->selected_paths)
	{
		GList *node2;
		for(node2 = img->selected_paths;node2 != NULL;node2 = node2->next) {
        gtk_tree_path_free(node2->data);
		}
		g_list_free (img->selected_paths);
		img->selected_paths = NULL;
	}
	/* Free the GList containing the paths where to paste */
	GList *node3;
	for(node3 = where_to_paste;node3 != NULL;node3 = node3->next) {
		gtk_tree_path_free(node3->data);
	}
	g_list_free (where_to_paste);

	/* Update display */
	img_set_statusbar_message(img, 0);

}

static void img_clear_audio_files(GtkButton * UNUSED(button), img_window_struct *img)
{
	gtk_list_store_clear(GTK_LIST_STORE(img->music_file_liststore));
    img_play_stop_selected_file(NULL, img);
	gtk_widget_set_sensitive(img->play_audio_button, FALSE);
	gtk_widget_set_sensitive(img->remove_audio_button, FALSE);
	gtk_label_set_text(GTK_LABEL(img->music_time_data), "");
	img_taint_project(img);
}

static void img_sub_textview_focus_in(GtkEventControllerFocus * UNUSED(controller), img_window_struct *img)
{
	gtk_widget_remove_accelerator (img->select_all_menu, img->accel_group, GDK_KEY_a, GDK_CONTROL_MASK);
	gtk_widget_remove_accelerator (img->remove_menu,     img->accel_group, GDK_KEY_Delete, 0);
}


static void img_sub_textview_focus_out(GtkEventControllerFocus * UNUSED(controller), img_window_struct *img)
{
	gtk_widget_add_accelerator (img->select_all_menu,"activate", img->accel_group, GDK_KEY_a, GDK_CONTROL_MASK, GTK_ACCEL_VISIBLE);
	gtk_widget_add_accelerator (img->remove_menu,    "activate", img->accel_group, GDK_KEY_Delete, 0, GTK_ACCEL_VISIBLE);
}

static gboolean img_on_drop_audio (GtkDropTarget * UNUSED(target), const GValue *value,
								   gdouble UNUSED(x), gdouble UNUSED(y),
								   img_window_struct *img)
{
	GSList *files, *l;
	gchar *filename, *ttime;
	GtkWidget *dialog;

	files = G_VALUE_HOLDS (value, GDK_TYPE_FILE_LIST) ?
			gdk_file_list_get_files (g_value_get_boxed (value)) : NULL;
	if (files == NULL)
	{
		dialog = gtk_message_dialog_new(GTK_WINDOW(img->photeko_window),GTK_DIALOG_MODAL,GTK_MESSAGE_ERROR,GTK_BUTTONS_OK,_("Sorry, I could not perform the operation!"));
		gtk_window_set_title(GTK_WINDOW(dialog),"Photeko");
		gtk_dialog_run (GTK_DIALOG (dialog));
		gtk_widget_destroy (GTK_WIDGET (dialog));
		return FALSE;
	}
	for (l = files; l; l = l->next)
	{
		filename = g_file_get_path (G_FILE (l->data));
		if (filename)
		{
			img_add_audio_files(filename,img);
			g_free(filename);
		}
	}
	ttime = img_convert_seconds_to_time(img->total_music_secs);
	gtk_label_set_text(GTK_LABEL(img->music_time_data), ttime);
	g_free(ttime);
	return TRUE;
}

static void img_activate_remove_button_music_liststore(GtkTreeModel * UNUSED(tree_model), GtkTreePath * UNUSED(path), GtkTreeIter *iter, img_window_struct *img)
{
	if (gtk_tree_model_get_iter_first(GTK_TREE_MODEL(img->music_file_liststore), iter) == TRUE)
	{
		gtk_widget_set_sensitive ( img->remove_audio_button, TRUE);
		gtk_widget_set_sensitive ( img->play_audio_button, TRUE);
	}
}

static void img_quit_menu(GtkMenuItem * UNUSED(menuitem), img_window_struct *img)
{
	if( ! img_quit_application( NULL, img ) )
		gtk_main_quit();
}

void img_iconview_selection_changed(GtkIconView *iconview, img_window_struct *img)
{
	GtkTreeModel *model;
	GtkTreeIter iter;
	gint dummy, nr_selected = 0;
	GList *selected = NULL;
	gchar *slide_info_msg = NULL, *selected_slide_nr = NULL;
	slide_struct *info_slide;

	if (img->export_is_running)
		return;
	/* While the preview plays, the highlighted slide follows it: reloading the
	 * picture at full size and rebuilding the side panels on every slide made
	 * the playback freeze. The editor is refreshed once when the preview ends. */
	if (img->preview_is_running)
		return;

	model = gtk_icon_view_get_model(iconview);

	selected = gtk_icon_view_get_selected_items(iconview);
	nr_selected = g_list_length(selected);
	img_set_total_slideshow_duration(img);

	if (selected == NULL)
	{
		img_set_statusbar_message(img,nr_selected);
		if( img->current_image )
		{
			cairo_surface_destroy( img->current_image );
			img->current_image = NULL;
		}
		img->current_slide = NULL;
		img_template_ui_update( img );
		gtk_widget_queue_draw( img->image_area );

		/* Disable slide settings */
        img_disable_videotab(img);

		if (img->slides_nr == 0)
			gtk_label_set_text(GTK_LABEL (img->total_time_data),"");

		gtk_widget_set_sensitive(img->edit_empty_slide, FALSE);
		return;
	}
	gtk_widget_set_sensitive(img->trans_duration,	TRUE);
	gtk_widget_set_sensitive(img->duration,			TRUE);
	gtk_widget_set_sensitive(img->transition_type,	TRUE);
	gtk_widget_set_sensitive(img->random_button,	TRUE);

	img->cur_nr_of_selected_slide = gtk_tree_path_get_indices(selected->data)[0]+1;
	selected_slide_nr = g_strdup_printf("%d",img->cur_nr_of_selected_slide);
	gtk_entry_set_text(GTK_ENTRY(img->slide_number_entry),selected_slide_nr);
	g_free(selected_slide_nr);

	gtk_tree_model_get_iter(model,&iter,selected->data);
	GList *node4;
	for(node4 = selected;node4 != NULL;node4 = node4->next) {
		gtk_tree_path_free(node4->data);
	}
	g_list_free (selected);
	gtk_tree_model_get(model,&iter,1,&info_slide,-1);
	img->current_slide = info_slide;

	/* Set the transition type */
	model = gtk_combo_box_get_model(GTK_COMBO_BOX(img->transition_type));

	/* Block "changed" signal from model to avoid rewriting the same value back into current slide. */
	g_signal_handlers_block_by_func(img->transition_type, (gpointer)img_combo_box_transition_type_changed, img);
	{
		GtkTreeIter   iter;
		GtkTreeModel *model;

		model = gtk_combo_box_get_model( GTK_COMBO_BOX( img->transition_type ) );
		gtk_tree_model_get_iter_from_string( model, &iter, info_slide->path );
		gtk_combo_box_set_active_iter(GTK_COMBO_BOX(img->transition_type), &iter );
	}
	g_signal_handlers_unblock_by_func(img->transition_type, (gpointer)img_combo_box_transition_type_changed, img);

	/* Moved this piece of code below the setting the transition, since we
	 * get false negatives in certain situations (eg.: if the previously
	 * selected transition doesn't have transition renderer set): */
	if (gtk_combo_box_get_active(GTK_COMBO_BOX(img->transition_type)) == 0)
		gtk_widget_set_sensitive(img->trans_duration,FALSE);
	else
		gtk_widget_set_sensitive(img->trans_duration,TRUE);

	/* Set the transition speed (one of the presets, or a free value) */
	dummy = img_speed_preset_index (info_slide->speed);
	g_signal_handlers_block_by_func((gpointer)img->trans_duration, (gpointer)img_combo_box_speed_changed, img);
	gtk_combo_box_set_active(GTK_COMBO_BOX(img->trans_duration),dummy);
	g_signal_handlers_unblock_by_func((gpointer)img->trans_duration, (gpointer)img_combo_box_speed_changed, img);
	g_signal_handlers_block_by_func((gpointer)img->trans_secs, (gpointer)img_trans_secs_changed, img);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(img->trans_secs), info_slide->speed > 0 ? info_slide->speed : NORMAL);
	g_signal_handlers_unblock_by_func((gpointer)img->trans_secs, (gpointer)img_trans_secs_changed, img);

	/* Set the transition duration */
	g_signal_handlers_block_by_func((gpointer)img->duration, (gpointer)img_spinbutton_value_changed, img);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(img->duration), info_slide->duration);
	g_signal_handlers_unblock_by_func((gpointer)img->duration, (gpointer)img_spinbutton_value_changed, img);

	/* Update Ken Burns display */
	img_update_stop_display( img, TRUE );

	/* Update subtitle widgets */
	img_update_subtitles_widgets( img );
	/* the side panel shows the title that plays over this slide */
	img_layer_select_for_slide( img, info_slide );
	img_template_ui_update( img );

	/* Enable/disable Edit empty slide menu item */
	if (info_slide->original_filename == NULL)
		gtk_widget_set_sensitive(img->edit_empty_slide, TRUE);
	else
		gtk_widget_set_sensitive(img->edit_empty_slide, FALSE);
	
	if (nr_selected > 1)
	{
		img_set_statusbar_message(img,nr_selected);
		img_ken_burns_update_sensitivity( img, FALSE, 0 );
		img_subtitle_update_sensitivity( img, 2 );
	}
	else
	{
		if (FALSE == info_slide->load_ok)
        {
            slide_info_msg = g_strdup_printf(_("File '%s' not found"), info_slide->original_filename);
            gtk_statusbar_push(GTK_STATUSBAR (img->statusbar), img->context_id, slide_info_msg);
            g_free (slide_info_msg);
            img_disable_videotab(img);
        }
        else
        {
            if (info_slide->o_filename != NULL)
            {
                if (info_slide->video_path)
                    slide_info_msg = g_strdup_printf("%s    %s: %.1f s    %s: %s",info_slide->video_path, _("Length"), info_slide->video_len, _("Sound"), info_slide->video_has_audio ? _("yes") : _("no"));
                else
                    slide_info_msg = g_strdup_printf("%s    %s: %s    %s: %s",info_slide->o_filename, _("Resolution"), info_slide->resolution, _("Type"), info_slide->type ? info_slide->type : "?");
                gtk_statusbar_push(GTK_STATUSBAR (img->statusbar), img->context_id, slide_info_msg);
                g_free(slide_info_msg);
            }
            img_ken_burns_update_sensitivity( img, TRUE, info_slide->no_points );
            img_subtitle_update_sensitivity( img, 1 );
        }
	}

	if( img->current_image )
	{
		cairo_surface_destroy( img->current_image );
		img->current_image = NULL;
	}
		
	/* This is not needed when in overview mode, since we're not displaying any
	 * large image preview. */
	if( img->mode == 0 )
	{
		if( ! info_slide->o_filename )
		{
			img_scale_gradient( info_slide->gradient,
								info_slide->g_start_point,
								info_slide->g_stop_point,
								info_slide->g_start_color,
								info_slide->g_stop_color,
								img->video_size[0],
								img->video_size[1], NULL,
								&img->current_image );
		}
		else
			/* Respect quality settings */
			img_scale_image( info_slide->p_filename,
								(gdouble)img->video_size[0] / img->video_size[1],
								0, img->video_size[1], img->distort_images,
								img->background_color, NULL, &img->current_image );
	}
}

void img_combo_box_transition_type_changed (GtkComboBox *combo, img_window_struct *img)
{
	GList        *selected,
				 *bak;
	GtkTreeIter   iter;
	GtkTreeModel *model;
	gpointer      address;
	slide_struct *info_slide;
	gint          transition_id;
	GtkTreePath  *p;
	gchar        *path;
	GdkPixbuf    *pix;

	/* Check if anything is selected and return if nothing is */
	selected = gtk_icon_view_get_selected_items(
					GTK_ICON_VIEW( img->active_icon ) );
	if( selected == NULL )
		return;

	/* Get information about selected transition */
	model = gtk_combo_box_get_model( combo );
	gtk_combo_box_get_active_iter( combo, &iter );
	gtk_tree_model_get( model, &iter, 0, &pix,
									  2, &address,
									  3, &transition_id,
									  -1 );

	/* If user applied None transition, make duration combo insensitive */
	if( transition_id == -1 )
		gtk_widget_set_sensitive( img->trans_duration, FALSE );
	else
		gtk_widget_set_sensitive( img->trans_duration, TRUE );

	/* Get string representation of the path, which will be
	 * saved inside slide */
	p = gtk_tree_model_get_path( model, &iter );
	path = gtk_tree_path_to_string( p );
	gtk_tree_path_free( p );

	/* Update all selected slides */
	model = GTK_TREE_MODEL( img->thumbnail_model );
	bak = selected;
	while (selected)
	{
		gtk_tree_model_get_iter( model, &iter, selected->data );
		gtk_tree_model_get( model, &iter, 1, &info_slide, -1 );
		gtk_list_store_set( GTK_LIST_STORE( model ), &iter, 2, pix, -1 );
		info_slide->render = (ImgRender)address;
		info_slide->transition_id = transition_id;
		g_free( info_slide->path );
		info_slide->path = g_strdup( path );

		/* If this is first slide, we need to copy transition
		 * to the last pseudo-slide too. */
		if( gtk_tree_path_get_indices( selected->data )[0] == 0 && img->bye_bye_transition)
			img->final_transition.render = (ImgRender)address;

		selected = selected->next;
	}
	g_free( path );
	if( pix )
		g_object_unref( G_OBJECT( pix ) );
	img_taint_project(img);
	img_report_slides_transitions( img );
	img_set_total_slideshow_duration( img );
	GList *node5;
	for(node5 = bak;node5 != NULL;node5 = node5->next) {
		gtk_tree_path_free(node5->data);
	}
	g_list_free( bak );
}

static void img_random_button_clicked(GtkButton * UNUSED(button), img_window_struct *img)
{
	GList        *selected,
				 *bak;
	GtkTreeIter   iter;
	GtkTreeModel *model;
	slide_struct *info_slide;
	GdkPixbuf    *pixbuf;

	model = GTK_TREE_MODEL( img->thumbnail_model );
	selected = gtk_icon_view_get_selected_items(GTK_ICON_VIEW (img->active_icon));
	if (selected == NULL)
		return;

	/* Avoiding GList memory leak. */
	bak = selected;
	while (selected)
	{
		gtk_tree_model_get_iter(model, &iter,selected->data);
		gtk_tree_model_get(model, &iter,1,&info_slide,-1);
		pixbuf = img_set_random_transition(img, info_slide);
		gtk_list_store_set( GTK_LIST_STORE( model ), &iter, 2, pixbuf, -1 );
		if( pixbuf )
			g_object_unref( G_OBJECT( pixbuf ) );

		/* If this is first slide, copy transition to last
		 * pseudo-slide */
		if( gtk_tree_path_get_indices( selected->data )[0] == 0 && img->bye_bye_transition)
			img->final_transition.render = info_slide->render;

		selected = selected->next;
	}
	img_taint_project(img);
	GList *node6;
	for(node6 = bak;node6 != NULL;node6 = node6->next) {
		gtk_tree_path_free(node6->data);
	}
	g_list_free(bak);

	/* This fixes enable/disable issue */
	img_iconview_selection_changed(GTK_ICON_VIEW(img->active_icon), img );
}

static void img_speed_combo_sync(GtkComboBox *combo, gpointer data)
{
	gint a = gtk_combo_box_get_active(combo);
	gint i;
	(void)data;
	speed_syncing = TRUE;
	if (a < 0 || a > 2)
	{
		/* a free length: no preset is lit */
		for (i = 0; i < 3; i++)
			gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(speed_chips[i]), FALSE);
	}
	else
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(speed_chips[a]), TRUE);
	speed_syncing = FALSE;
}

static void img_speed_chip_toggled(GtkToggleButton *b, img_window_struct *img)
{
	gint idx = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(b), "speed-index"));

	if (speed_syncing || !gtk_toggle_button_get_active(b))
		return;
	if (gtk_combo_box_get_active(GTK_COMBO_BOX(img->trans_duration)) != idx)
		gtk_combo_box_set_active(GTK_COMBO_BOX(img->trans_duration), idx);
}

static void img_apply_transition_to_all(GtkButton *button, img_window_struct *img)
{
	GtkTreeModel *model = GTK_TREE_MODEL(img->thumbnail_model);
	GtkTreeIter   it, cur;
	slide_struct *src = img->current_slide, *s;
	GdkPixbuf    *pix = NULL;
	gboolean      found = FALSE, first = TRUE;
	(void)button;

	if (!src || !gtk_tree_model_get_iter_first(model, &it))
		return;
	do
	{
		gtk_tree_model_get(model, &it, 1, &s, -1);
		if (s == src) { cur = it; found = TRUE; break; }
	}
	while (gtk_tree_model_iter_next(model, &it));
	if (!found)
		return;
	gtk_tree_model_get(model, &cur, 2, &pix, -1);

	gtk_tree_model_get_iter_first(model, &it);
	do
	{
		gtk_tree_model_get(model, &it, 1, &s, -1);
		if (s != src)
		{
			s->transition_id = src->transition_id;
			s->render = src->render;
			g_free(s->path);
			s->path = g_strdup(src->path);
			gtk_list_store_set(img->thumbnail_model, &it, 2, pix, -1);
		}
		s->speed = src->speed;
		if (first && img->bye_bye_transition)
		{
			img->final_transition.render = s->render;
			img->final_transition.speed = s->speed;
		}
		first = FALSE;
	}
	while (gtk_tree_model_iter_next(model, &it));
	if (pix)
		g_object_unref(pix);
	img_set_total_slideshow_duration(img);
	img_taint_project(img);
	img_report_slides_transitions(img);
}

static GdkPixbuf *
img_set_random_transition( img_window_struct *img,
						   slide_struct      *info_slide )
{
	gint          nr;
	gint          r1, r2;
	gpointer      address;
	gint          transition_id;
	GtkTreeModel *model;
	GtkTreeIter   iter;
	gchar         path[10];
	GdkPixbuf    *pix;

	/* Get tree store that holds transitions */
	model = gtk_combo_box_get_model( GTK_COMBO_BOX( img->transition_type ) );

	/* Get number of top-levels (categories) and select one */
	nr = gtk_tree_model_iter_n_children( model, NULL );

	/* Fix crash if no modules are loaded */
	if( nr < 2 )
		return( NULL );

	/* Pick random transitions until one is allowed in the current video
	 * category (the "Random" button must respect the filter too). */
	{
		gint tries;
		gint nfam = nr;

		for( tries = 0; tries < 200; tries++ )
		{
			gchar *family = NULL;
			gint   tid = 0;

			r1 = g_random_int_range( 1, nfam );
			g_snprintf( path, sizeof( path ), "%d", r1 );
			gtk_tree_model_get_iter_from_string( model, &iter, path );
			gtk_tree_model_get( model, &iter, 1, &family, -1 );

			/* Get number of transitions in selected family and select one */
			nr = gtk_tree_model_iter_n_children( model, &iter );
			if( nr < 1 )
			{
				g_free( family );
				continue;
			}
			r2 = g_random_int_range( 0, nr );
			g_snprintf( path, sizeof( path ), "%d:%d", r1, r2 );
			gtk_tree_model_get_iter_from_string( model, &iter, path );
			gtk_tree_model_get( model, &iter, 3, &tid, -1 );
			if( img_category_allows_transition( family, tid ) )
			{
				g_free( family );
				break;
			}
			g_free( family );
		}
	}

	gtk_tree_model_get( model, &iter, 0, &pix, 2, &address, 3, &transition_id, -1 );
	info_slide->transition_id = transition_id;
	info_slide->render = (ImgRender)address;

	/* Prevent leak here */
	if( info_slide->path )
		g_free( info_slide->path );
	info_slide->path = g_strdup( path );

	/* Select proper iter in transition model */
	g_signal_handlers_block_by_func((gpointer)img->transition_type, (gpointer)img_combo_box_transition_type_changed, img);	
	gtk_combo_box_set_active_iter(GTK_COMBO_BOX(img->transition_type), &iter);
	/* Update the slide dialog report in real time */
	img_report_slides_transitions(img);
	g_signal_handlers_unblock_by_func((gpointer)img->transition_type, (gpointer)img_combo_box_transition_type_changed, img);	

	return( pix );
}

static gint img_speed_preset_index (gdouble v)
{
	if (fabs (v - FAST) < 0.05)
		return 0;
	if (fabs (v - NORMAL) < 0.05)
		return 1;
	if (fabs (v - SLOW) < 0.05)
		return 2;
	return -1;
}

/* Sets the transition length of the selected slides */
static void img_apply_trans_speed (img_window_struct *img, gdouble duration)
{
	GList *selected, *bak;
	GtkTreeIter iter;
	GtkTreeModel *model;
	slide_struct *info_slide;

	model = GTK_TREE_MODEL( img->thumbnail_model );
	selected = gtk_icon_view_get_selected_items(GTK_ICON_VIEW (img->active_icon));
	if (selected == NULL)
		return;

	duration = CLAMP (floor (duration * 10.0 + 0.5) / 10.0, 0.5, 10.0);

	bak = selected;
	while (selected)
	{
		gtk_tree_model_get_iter(model, &iter,selected->data);
		gtk_tree_model_get(model, &iter,1,&info_slide,-1);
		if (info_slide->speed != duration)
		{
			info_slide->speed = duration;
			img_taint_project(img);
		}

		/* If we're modifying first slide, we need to modify
		 * last pseudo-slide too. */
		if( gtk_tree_path_get_indices( selected->data )[0] == 0 && img->bye_bye_transition)
			img->final_transition.speed = duration;

		selected = selected->next;
	}
	img_set_total_slideshow_duration(img);
	g_list_free_full(bak, (GDestroyNotify) gtk_tree_path_free);
}

static void img_combo_box_speed_changed (GtkComboBox *combo, img_window_struct *img)
{
	gint    speed = gtk_combo_box_get_active(combo);
	gdouble duration;

	if (speed < 0)
		return;
	duration = speed == 0 ? FAST : (speed == 1 ? NORMAL : SLOW);
	g_signal_handlers_block_by_func(img->trans_secs, (gpointer) img_trans_secs_changed, img);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(img->trans_secs), duration);
	g_signal_handlers_unblock_by_func(img->trans_secs, (gpointer) img_trans_secs_changed, img);
	img_apply_trans_speed (img, duration);
}

static void img_trans_secs_changed (GtkSpinButton *spin, img_window_struct *img)
{
	gdouble v = gtk_spin_button_get_value (spin);

	g_signal_handlers_block_by_func(img->trans_duration, (gpointer) img_combo_box_speed_changed, img);
	gtk_combo_box_set_active(GTK_COMBO_BOX(img->trans_duration), img_speed_preset_index (v));
	g_signal_handlers_unblock_by_func(img->trans_duration, (gpointer) img_combo_box_speed_changed, img);
	img_apply_trans_speed (img, v);
}

/* Used by the timeline when the edge of a transition is dragged */
void img_set_trans_seconds (img_window_struct *img, gdouble v)
{
	gtk_spin_button_set_value (GTK_SPIN_BUTTON (img->trans_secs), CLAMP (floor (v * 10.0 + 0.5) / 10.0, 0.5, 10.0));
}

static void img_select_all_thumbnails(GtkMenuItem * UNUSED(item), img_window_struct *img)
{
	gtk_icon_view_select_all(GTK_ICON_VIEW (img->active_icon));
}

static void img_unselect_all_thumbnails(GtkMenuItem * UNUSED(item), img_window_struct *img)
{
	gtk_icon_view_unselect_all(GTK_ICON_VIEW (img->active_icon));
}

static void img_goto_line_entry_activate(GtkWidget * UNUSED(entry), img_window_struct *img)
{
	gint slide;
	GtkTreePath *path;

	slide = strtol(gtk_entry_get_text(GTK_ENTRY(img->slide_number_entry)), NULL, 10);
	if (slide > 0 && slide <= img->slides_nr)
	{
		gtk_icon_view_unselect_all(GTK_ICON_VIEW (img->active_icon));
		path = gtk_tree_path_new_from_indices(slide-1,-1);
		gtk_icon_view_set_cursor (GTK_ICON_VIEW (img->active_icon), path, NULL, FALSE);
		gtk_icon_view_select_path (GTK_ICON_VIEW (img->active_icon), path);
		gtk_icon_view_scroll_to_path (GTK_ICON_VIEW (img->active_icon), path, FALSE, 0, 0);
		gtk_tree_path_free (path);
	}
}

/* None, Modern, Cinematic, then the families of effect packs, then the rest */
static gint img_family_rank (GtkTreeModel *model, GtkTreeIter *it, const gchar *name)
{
	(void) model; (void) it;
	if (strcmp (name, _("None")) == 0)
		return 0;
	if (strcmp (name, "Modern") == 0)
		return 1;
	if (strcmp (name, "Cinematic") == 0)
		return 2;
	return img_is_pack_family (name) ? 3 : 4;
}

static gint img_sort_none_before_other(GtkTreeModel *model,GtkTreeIter *a,GtkTreeIter *b,gpointer UNUSED(data))
{
	gchar *name1, *name2;
	gint i, r1, r2;

	gtk_tree_model_get(model, a, 1, &name1, -1);
	gtk_tree_model_get(model, b, 1, &name2, -1);
	if (! name1 || ! name2)
	{
		i = name1 ? 1 : ( name2 ? -1 : 0 );
		g_free(name1);
		g_free(name2);
		return i;
	}
	/* families are ranked; transitions inside a family keep their order */
	if (gtk_tree_model_iter_has_child (model, a) || gtk_tree_model_iter_has_child (model, b) ||
	    strcmp (name1, _("None")) == 0 || strcmp (name2, _("None")) == 0)
	{
		r1 = img_family_rank (model, a, name1);
		r2 = img_family_rank (model, b, name2);
		i = r1 != r2 ? r1 - r2 : g_strcmp0 (name1, name2);
	}
	else
		i = g_strcmp0 (name1, name2);

	g_free(name1);
	g_free(name2);
	return i;	
}

static void img_check_numeric_entry (GtkEditable *entry, gchar *text, gint UNUSED(length), gint * UNUSED(position), gpointer  UNUSED(data))
{
	if(*text < '0' || *text > '9')
		g_signal_stop_emission_by_name( (gpointer)entry, "insert-text" );
}

/*
 * img_iconview_selection_button_press:
 *
 * This is a temporary hack that should do the job of unselecting slides if
 * single slide should be selected after select all.
 */
static void
img_iconview_selection_button_press( GtkGestureClick  *gesture,
									 gint              UNUSED(n_press),
									 gdouble           UNUSED(x),
									 gdouble           UNUSED(y),
									 img_window_struct * UNUSED(img) )
{
	GtkWidget       *widget = gtk_event_controller_get_widget( GTK_EVENT_CONTROLLER( gesture ) );
	GdkModifierType  state  = gtk_event_controller_get_current_event_state( GTK_EVENT_CONTROLLER( gesture ) );
	guint            button = gtk_gesture_single_get_current_button( GTK_GESTURE_SINGLE( gesture ) );

	if( ( button == 1 ) && ! ( state & ( GDK_SHIFT_MASK | GDK_CONTROL_MASK ) ) )
		gtk_icon_view_unselect_all( GTK_ICON_VIEW( widget ) );
}

static gboolean
img_scroll_thumb( GtkEventControllerScroll *controller,
				  gdouble                   dx,
				  gdouble                   dy,
				  img_window_struct * UNUSED(img) )
{
	GtkWidget     *widget = gtk_event_controller_get_widget( GTK_EVENT_CONTROLLER( controller ) );
	GtkAdjustment *adj;
	gdouble        page, step, upper, value, offset;

	adj = gtk_scrolled_window_get_hadjustment( GTK_SCROLLED_WINDOW( widget ) );

	page  = gtk_adjustment_get_page_size( adj );
	step  = gtk_adjustment_get_step_increment( adj );
	upper = gtk_adjustment_get_upper( adj );
	value = gtk_adjustment_get_value( adj );

	/* one of the deltas is 0 depending on the direction */
	offset = step * ( dx + dy );

	gtk_adjustment_set_value( adj, CLAMP( value + offset, 0, upper - page ) );
	return( TRUE );
}

/* ---- Help > Keyboard shortcuts (Ctrl+?) ---- */

typedef struct { const gchar *keys, *what; } KeyRow;

static void
shortcuts_section( GtkWidget *grid, gint *row, const gchar *title, const KeyRow *r, gint n )
{
	GtkWidget *h = gtk_label_new( NULL );
	gchar     *m = g_markup_printf_escaped( "<b>%s</b>", title );
	gint       i;

	gtk_label_set_markup( GTK_LABEL( h ), m );
	g_free( m );
	gtk_label_set_xalign( GTK_LABEL( h ), 0 );
	gtk_widget_set_margin_top( h, *row ? 14 : 0 );
	gtk_widget_set_margin_bottom( h, 4 );
	gtk_grid_attach( GTK_GRID( grid ), h, 0, (*row)++, 2, 1 );
	for( i = 0; i < n; i++ )
	{
		GtkWidget *k = gtk_label_new( _( r[i].keys ) ), *w = gtk_label_new( _( r[i].what ) );

		gtk_widget_add_css_class( k, "keycap" );
		gtk_label_set_xalign( GTK_LABEL( k ), 0 );
		gtk_widget_set_halign( k, GTK_ALIGN_START );
		gtk_widget_set_valign( k, GTK_ALIGN_START );
		gtk_label_set_xalign( GTK_LABEL( w ), 0 );
		gtk_label_set_wrap( GTK_LABEL( w ), TRUE );
		gtk_widget_set_hexpand( w, TRUE );
		gtk_grid_attach( GTK_GRID( grid ), k, 0, *row, 1, 1 );
		gtk_grid_attach( GTK_GRID( grid ), w, 1, (*row)++, 1, 1 );
	}
}

static gboolean
shortcuts_key( GtkEventControllerKey *c, guint keyval, guint code, GdkModifierType st, GtkWidget *win )
{
	(void)c; (void)code; (void)st;
	if( keyval == GDK_KEY_Escape )
	{
		gtk_window_close( GTK_WINDOW( win ) );
		return( TRUE );
	}
	return( FALSE );
}

static void
img_show_shortcuts( GtkWidget *item, img_window_struct *img )
{
	static GtkWidget *win = NULL;
	static const KeyRow general[] = {
		{ N_("Ctrl+N"), N_("New project") }, { N_("Ctrl+O"), N_("Open a project") },
		{ N_("Ctrl+S"), N_("Save the project") }, { N_("Ctrl+W"), N_("Close the slideshow") },
		{ N_("Ctrl+Enter"), N_("Export the video") }, { N_("Ctrl+P"), N_("Video properties") }, { N_("Ctrl+Z"), N_("Undo") },
		{ N_("Ctrl+Y or Ctrl+Shift+Z"), N_("Redo") }, { N_("F1"), N_("Help") },
		{ N_("Ctrl+?"), N_("This list of shortcuts") }, { N_("F11"), N_("Full screen") } };
	static const KeyRow preview[] = {
		{ N_("Space"), N_("Play or pause the preview, with music (anywhere in the window)") },
		{ N_("J / K / L"), N_("Back 5 s / pause / play") },
		{ N_("Ctrl+Shift+P"), N_("Preview in full screen, in a loop") } };
	static const KeyRow slides[] = {
		{ N_("Del"), N_("Delete the selected slides") },
		{ N_("Ctrl+A / Ctrl+Shift+A"), N_("Select all / none") },
		{ N_("Ctrl+X, Ctrl+C, Ctrl+V"), N_("Cut, copy and paste slides") },
		{ N_("Ctrl+F"), N_("Flip") }, { N_("Ctrl+U / Ctrl+R"), N_("Rotate left / right") } };
	static const KeyRow canvas[] = {
		{ N_("Drag"), N_("Move a title, the slide text or a logo (it snaps to margins and centre)") },
		{ N_("Shift + drag"), N_("Move without snapping") },
		{ N_("Drag a corner"), N_("Change the size of a title or a logo") },
		{ N_("Arrows / Shift+arrows"), N_("Nudge 1 px / 10 px") },
		{ N_("Esc"), N_("Clear the selection") }, { N_("Del"), N_("Remove the selected logo") } };
	static const KeyRow timeline[] = {
		{ N_("X"), N_("Razor tool") }, { N_("M"), N_("Spacer tool") }, { N_("Esc"), N_("Selection tool; clear the selection") },
		{ N_("S or Shift+R"), N_("Split at the marked time") }, { N_("Del"), N_("Delete the selected part") },
		{ N_("Shift+Del"), N_("Delete and close the gap") }, { N_("G"), N_("Add or remove a marker") },
		{ N_("I / O"), N_("Start / end of the zone") }, { N_("Z"), N_("Lift the zone (leaves the gap)") },
		{ N_("Shift+X"), N_("Extract the zone (closes the gap)") },
		{ N_("Ctrl+← / Ctrl+→"), N_("Previous / next marker") },
		{ N_("Alt+← / Alt+→ or ↑ / ↓"), N_("Previous / next edit point") },
		{ N_("Home / End"), N_("Start / end") }, { N_("← / →"), N_("One frame") },
		{ N_("Shift+← / Shift+→"), N_("One second") }, { N_("+ / − or Ctrl + wheel"), N_("Zoom") } };
	GtkWidget *sc, *grid, *outer, *hint;
	gint       row = 0;
	(void)item;

	if( win )
	{
		gtk_window_present( GTK_WINDOW( win ) );
		return;
	}
	{
		static gboolean css = FALSE;
		if( ! css )
		{
			GtkCssProvider *p = gtk_css_provider_new();
			gtk_css_provider_load_from_data( p, ".keycap { font-family: monospace; font-weight: 700; padding: 2px 8px;"
											 " border-radius: 6px; background: alpha(currentColor, 0.09);"
											 " border: 1px solid alpha(currentColor, 0.18); }", -1 );
			gtk_style_context_add_provider_for_display( gdk_display_get_default(), GTK_STYLE_PROVIDER( p ),
														GTK_STYLE_PROVIDER_PRIORITY_APPLICATION );
			g_object_unref( p );
			css = TRUE;
		}
	}
	win = gtk_window_new();
	gtk_window_set_title( GTK_WINDOW( win ), _("Keyboard shortcuts") );
	gtk_window_set_transient_for( GTK_WINDOW( win ), GTK_WINDOW( img->photeko_window ) );
	gtk_window_set_default_size( GTK_WINDOW( win ), 620, 640 );
	g_object_add_weak_pointer( G_OBJECT( win ), (gpointer *)&win );

	outer = gtk_box_new( GTK_ORIENTATION_VERTICAL, 0 );
	sc = gtk_scrolled_window_new();
	gtk_widget_set_vexpand( sc, TRUE );
	grid = gtk_grid_new();
	gtk_grid_set_column_spacing( GTK_GRID( grid ), 16 );
	gtk_grid_set_row_spacing( GTK_GRID( grid ), 6 );
	gtk_widget_set_margin_top( grid, 18 ); gtk_widget_set_margin_bottom( grid, 18 );
	gtk_widget_set_margin_start( grid, 22 ); gtk_widget_set_margin_end( grid, 22 );
	shortcuts_section( grid, &row, _("General"), general, G_N_ELEMENTS( general ) );
	shortcuts_section( grid, &row, _("Preview"), preview, G_N_ELEMENTS( preview ) );
	shortcuts_section( grid, &row, _("Slides"), slides, G_N_ELEMENTS( slides ) );
	shortcuts_section( grid, &row, _("Titles and logos in the preview"), canvas, G_N_ELEMENTS( canvas ) );
	shortcuts_section( grid, &row, _("Timeline (click it first)"), timeline, G_N_ELEMENTS( timeline ) );
	gtk_scrolled_window_set_child( GTK_SCROLLED_WINDOW( sc ), grid );
	gtk_box_append( GTK_BOX( outer ), sc );
	hint = gtk_label_new( _("The menu ☰ shows these and every other command.") );
	gtk_widget_set_opacity( hint, 0.65 );
	gtk_widget_set_margin_top( hint, 6 ); gtk_widget_set_margin_bottom( hint, 10 );
	gtk_box_append( GTK_BOX( outer ), hint );
	gtk_window_set_child( GTK_WINDOW( win ), outer );
	{
		/* Esc closes it */
		GtkEventController *kc = gtk_event_controller_key_new();
		g_signal_connect( kc, "key-pressed", G_CALLBACK( shortcuts_key ), win );
		gtk_widget_add_controller( win, kc );
	}
	gtk_window_present( GTK_WINDOW( win ) );
}

static void img_show_uri(GtkMenuItem * UNUSED(menuitem), img_window_struct *img)
{
	/* The help is in html/<language>/index.html. Try the languages the
	 * program runs in (LANGUAGE, then LANG...: "pt_BR.UTF-8", "pt_BR", "pt"),
	 * and English when none of them has a help page. */
	const gchar * const *names = g_get_language_names();
	gchar *path = NULL;
	gchar *uri;
	gint   i;

	for( i = 0; names[i] && ! path; i++ )
	{
		gchar *p;

		if( strchr( names[i], '.' ) || strchr( names[i], '@' ) || ! strcmp( names[i], "C" ) )
			continue;
		p = g_strconcat( DATADIR, "/doc/", PACKAGE, "/html/", names[i], "/index.html", NULL );
		if( g_file_test( p, G_FILE_TEST_EXISTS ) )
			path = p;
		else if( strlen( names[i] ) == 2 )
		{
			/* "pt" alone: use a regional help such as pt_BR */
			gchar *q = g_strconcat( DATADIR, "/doc/", PACKAGE, "/html/", names[i], "_BR/index.html", NULL );

			g_free( p );
			if( g_file_test( q, G_FILE_TEST_EXISTS ) )
				path = q;
			else
				g_free( q );
		}
		else
			g_free( p );
	}
	if( ! path )
		path = g_strconcat( DATADIR, "/doc/", PACKAGE, "/html/en/index.html", NULL );
	img_message( img, FALSE, "%s\n", path );

	uri = g_filename_to_uri( path, NULL, NULL );
	if( uri )
		gtk_show_uri( GTK_WINDOW( img->photeko_window ), uri, GDK_CURRENT_TIME );
	g_free( uri );
	g_free( path );
}

void
img_queue_subtitle_update( GtkTextBuffer     * UNUSED(buffer),
						   img_window_struct *img )
{
	/* This queue enables us to avoid sensless copying and redrawing when typing
	 * relatively fast (limit is cca. 3 keypresses per second) */
	if( img->subtitle_update_id )
		g_source_remove( img->subtitle_update_id );

	img_taint_project(img);

	img->subtitle_update_id =
			g_timeout_add( 300, (GSourceFunc)img_subtitle_update, img );
}

static GtkWidget *
img_create_subtitle_animation_combo( void )
{
	GtkWidget       *combo;
	GtkListStore    *store;
	TextAnimation   *animations;
	gint             no_anims;
	register gint    i;
	GtkTreeIter      iter;
	GtkCellRenderer *cell;

	store = gtk_list_store_new( 3, G_TYPE_STRING, G_TYPE_POINTER, G_TYPE_INT );

	no_anims = img_get_text_animation_list( &animations );
	for( i = 0; i < no_anims; i++ )
	{
		gtk_list_store_append( store, &iter );
		gtk_list_store_set( store, &iter, 0, animations[i].name,
										  1, animations[i].func,
										  2, animations[i].id,
										  -1 );
	}
	img_free_text_animation_list( no_anims, animations );

	combo = gtk_combo_box_new_with_model( GTK_TREE_MODEL( store ) );
	g_object_unref( G_OBJECT( store ) );

	cell = gtk_cell_renderer_text_new();
	gtk_cell_layout_pack_start( GTK_CELL_LAYOUT( combo ), cell, TRUE );
	gtk_cell_layout_add_attribute( GTK_CELL_LAYOUT( combo ), cell, "text", 0 );

	return( combo );
}

static gboolean img_subtitle_update( img_window_struct *img )
{
	gboolean     has_subtitle;
	GtkTreeIter	 iter;  
	GList       *list;

	if( img->current_slide->subtitle )
	{
		g_free( img->current_slide->subtitle );
		img->current_slide->subtitle = NULL;
	}
	has_subtitle = 1 < gtk_text_buffer_get_char_count( img->slide_text_buffer );
	if( has_subtitle )
	{	
		img_store_rtf_buffer_content(img);
	}
	list = gtk_icon_view_get_selected_items(
				GTK_ICON_VIEW( img->active_icon ) );
	gtk_tree_model_get_iter( GTK_TREE_MODEL( img->thumbnail_model ),
							 &iter, list->data );
	GList *node8;
	for(node8 = list;node8 != NULL;node8 = node8->next) {
		gtk_tree_path_free(node8->data);
	}
	g_list_free( list );
	gtk_list_store_set( GTK_LIST_STORE( img->thumbnail_model ), &iter,
						3, has_subtitle, -1 );

	/* Queue redraw */
	gtk_widget_queue_draw( img->image_area );

	/* Set source id to zero and remove itself from main context */
	img->subtitle_update_id = 0;

	return( FALSE );
}

void
img_text_font_set( GtkFontButton     *button,
				   img_window_struct *img )
{
	const gchar *string;
	
	string = gtk_font_button_get_font_name( button );

	img_update_sub_properties( img, NULL, -1, -1, string, NULL, NULL, NULL, NULL,
								img->current_slide->top_border, img->current_slide->bottom_border, img->current_slide->alignment, -1);

	gtk_widget_queue_draw( img->image_area );
	img_taint_project(img);
}

void
img_text_anim_set( GtkComboBox       *combo,
				   img_window_struct *img )
{
	GtkTreeModel      *model;
	GtkTreeIter        iter;
	TextAnimationFunc  anim;
	gint               anim_id;

	model = gtk_combo_box_get_model( combo );
	gtk_combo_box_get_active_iter( combo, &iter );
	gtk_tree_model_get( model, &iter, 1, &anim, 2, &anim_id, -1 );

	img_update_sub_properties( img, anim, anim_id, -1, NULL, NULL, NULL, NULL, NULL, 
								img->current_slide->top_border, img->current_slide->bottom_border, img->current_slide->alignment, -1);

	/* Speed should be disabled when None is in effect */
	gtk_widget_set_sensitive( img->sub_anim_duration,
							  (gboolean)gtk_combo_box_get_active( combo ) );

	gtk_widget_queue_draw( img->image_area );
	img_taint_project(img);
}

void
img_font_color_changed( GtkColorButton    *button,
						img_window_struct *img )
{
	GdkColor color;
	guint16  alpha;
	gchar	 *rgb;
	gdouble  font_color[4];
	gboolean 	selection;
	GtkTextIter start, end;
	GtkTextTag 	*tag;

	gtk_color_button_get_color( button, &color );
	alpha = gtk_color_button_get_alpha( button  );
	
	selection = gtk_text_buffer_get_selection_bounds(img->slide_text_buffer, &start, &end);
	if (selection > 0)
	{
		rgb = gdk_color_to_string(&color);
		tag = gtk_text_tag_table_lookup(img->tag_table, "foreground");
		g_object_set(tag, "foreground", rgb, NULL);
		g_free(rgb);
		gtk_text_buffer_apply_tag(img->slide_text_buffer, tag, &start, &end);
		img_store_rtf_buffer_content(img);
	}
	else
	{
		font_color[0] = (gdouble)color.red   / 0xffff;
		font_color[1] = (gdouble)color.green / 0xffff;
		font_color[2] = (gdouble)color.blue  / 0xffff;
		font_color[3] = (gdouble)alpha       / 0xffff;
 		img_update_sub_properties( img, NULL, -1, -1, NULL, font_color, NULL, NULL, NULL,
								img->current_slide->top_border, img->current_slide->bottom_border, img->current_slide->alignment, -1);
	}
	gtk_widget_queue_draw( img->image_area );
	img_taint_project(img);
}

void
img_font_brdr_color_changed( GtkColorButton    *button,
                          img_window_struct *img )
{
    GdkColor color;
    guint16  alpha;
    gdouble  font_brdr_color[4];

    gtk_color_button_get_color( button, &color );
    alpha = gtk_color_button_get_alpha( button  );

	font_brdr_color[0] = (gdouble)color.red   / 0xffff;
	font_brdr_color[1] = (gdouble)color.green / 0xffff;
	font_brdr_color[2] = (gdouble)color.blue  / 0xffff;
	font_brdr_color[3] = (gdouble)alpha       / 0xffff;
   	img_update_sub_properties( img, NULL, -1, -1, NULL, NULL, font_brdr_color, NULL, NULL,
							img->current_slide->top_border, img->current_slide->bottom_border, img->current_slide->alignment, -1);

	gtk_widget_queue_draw( img->image_area );
	img_taint_project(img);
}

void
img_font_bg_color_changed( GtkColorButton    *button,
                          img_window_struct *img )
{
    GdkColor color;
    guint16  alpha;
	gchar	 *rgb;
	gdouble  font_bgcolor[4];
	gboolean 	selection;
    GtkTextIter start, end;
	GtkTextTag 	*tag;

    gtk_color_button_get_color( button, &color );
    alpha = gtk_color_button_get_alpha( button  );

	selection = gtk_text_buffer_get_selection_bounds(img->slide_text_buffer, &start, &end);
	if (selection > 0)
	{
		rgb = gdk_color_to_string(&color);
		tag = gtk_text_tag_table_lookup(img->tag_table, "background");
		g_object_set(tag, "background", rgb, NULL);
		g_free(rgb);
		gtk_text_buffer_apply_tag(img->slide_text_buffer, tag, &start, &end);
		img_store_rtf_buffer_content(img);
	}
	else
	{
		font_bgcolor[0] = (gdouble)color.red   / 0xffff;
		font_bgcolor[1] = (gdouble)color.green / 0xffff;
		font_bgcolor[2] = (gdouble)color.blue  / 0xffff;
		font_bgcolor[3] = (gdouble)alpha       / 0xffff;
	
		img_update_sub_properties( img, NULL, -1, -1, NULL, NULL, NULL, font_bgcolor, NULL, 
								img->current_slide->top_border, img->current_slide->bottom_border, img->current_slide->alignment, -1);
	}
    gtk_widget_queue_draw( img->image_area );
    img_taint_project(img);
}

void
img_sub_border_color_changed( GtkColorButton    *button,
                          img_window_struct *img )
{
    GdkColor color;
    guint16  alpha;
    gdouble  font_bgcolor[4];

    gtk_color_button_get_color( button, &color );
    alpha = gtk_color_button_get_alpha( button  );

    font_bgcolor[0] = (gdouble)color.red   / 0xffff;
    font_bgcolor[1] = (gdouble)color.green / 0xffff;
    font_bgcolor[2] = (gdouble)color.blue  / 0xffff;
    font_bgcolor[3] = (gdouble)alpha       / 0xffff;

    img_update_sub_properties( img, NULL, -1, -1, NULL, NULL, NULL, NULL, font_bgcolor, 
								img->current_slide->top_border, img->current_slide->bottom_border, img->current_slide->alignment, -1);
    img_taint_project(img);

    gtk_widget_queue_draw( img->image_area );
}

void
img_combo_box_anim_speed_changed( GtkSpinButton       *spinbutton,
								  img_window_struct *img )
{
	gint speed;

	speed = gtk_spin_button_get_value_as_int(spinbutton);
	img_update_sub_properties( img, NULL, -1, speed, NULL, NULL, NULL, NULL, NULL, 
								img->current_slide->top_border, img->current_slide->bottom_border, img->current_slide->alignment, -1);
	img_taint_project(img);
}

void img_sub_border_width_changed( GtkSpinButton       *spinbutton,
								  img_window_struct *img )
{
	gint width;

	width = gtk_spin_button_get_value_as_int(spinbutton);
	img_update_sub_properties( img, NULL, -1, -1, NULL, NULL, NULL, NULL, NULL, 
								img->current_slide->top_border, img->current_slide->bottom_border, -1, width);

	gtk_widget_queue_draw( img->image_area );
	img_taint_project(img);
}

void
img_disable_videotab (img_window_struct *img)
{
    gtk_widget_set_sensitive(img->random_button, FALSE);
    gtk_widget_set_sensitive(img->transition_type, FALSE);
    gtk_widget_set_sensitive(img->duration, FALSE);
    gtk_widget_set_sensitive(img->trans_duration,   FALSE);

    img_ken_burns_update_sensitivity (img, FALSE, 0);
    img_subtitle_update_sensitivity (img, 0);
}


void
img_ken_burns_update_sensitivity( img_window_struct *img,
								  gboolean           slide_selected,
								  gint               no_points )
{
	/* Modes of operation:
	 *   3 - disable all
	 *   2 - enable duration, zoom and add
	 *   1 - disable only navigation
	 *   0 - enable all
	 */
	gint mode = 3;

	if( slide_selected )
	{
		switch( no_points )
		{
			case 0:
				mode = 2;
				break;

			case 1:
				mode = 1;
				break;

			default:
				mode = 0;
				break;
		}
	}

	/* Disable all - this is starting state */
	gtk_widget_set_sensitive( img->ken_left,     FALSE );
	gtk_widget_set_sensitive( img->ken_entry,    FALSE );
	gtk_widget_set_sensitive( img->ken_right,    FALSE );
	gtk_widget_set_sensitive( img->ken_duration, FALSE );
	gtk_widget_set_sensitive( img->ken_zoom,     FALSE );
	gtk_widget_set_sensitive( img->ken_add,      FALSE );
	gtk_widget_set_sensitive( img->ken_remove,   FALSE );
	gtk_widget_set_sensitive( img->ken_fill,     FALSE );

	/* Enabler */
	switch( mode ) /* THIS SWITCH IS IN FALL-THROUGH MODE!! */
	{
		case 0: /* Enable all */
			gtk_widget_set_sensitive( img->ken_left,     TRUE );
			gtk_widget_set_sensitive( img->ken_entry,    TRUE );
			gtk_widget_set_sensitive( img->ken_right,    TRUE );
			// fall through
		case 1: /* Disable navigation only */
			gtk_widget_set_sensitive( img->ken_remove,   TRUE );
			// fall through
		case 2: /* Only adding is enabled */
			gtk_widget_set_sensitive( img->ken_fill,     TRUE );
			gtk_widget_set_sensitive( img->ken_add,      TRUE );
			gtk_widget_set_sensitive( img->ken_zoom,     TRUE );
			gtk_widget_set_sensitive( img->ken_duration, TRUE );
			// fall through
		case 3: /* Disable all */
			break;
	}
}

void
img_subtitle_update_sensitivity( img_window_struct *img,
								 gint               mode )
{
	/* Modes:
	 *  0 - disable all
	 *  1 - enable all
	 *  2 - enable all but text field
	 */

	/* Text view is special, since it cannot handle multiple slides */
	gtk_widget_set_sensitive( img->sub_textview,
							  ( mode == 2 ? FALSE : (gboolean)mode ) );

	/* Let's delete the textbuffer when no slide is selected */
	if( mode == 0 || mode == 2 )
	{
		g_signal_handlers_block_by_func( (gpointer)img->slide_text_buffer,
										 (gpointer)img_queue_subtitle_update,
										 img );
		g_object_set( G_OBJECT( img->slide_text_buffer ), "text", "", NULL );
		g_signal_handlers_unblock_by_func( (gpointer)img->slide_text_buffer,
										   (gpointer)img_queue_subtitle_update,
										   img );
	}

	/* Animation duration is also special, since it shoudl be disabled when None
	 * animation is selected. */
	if( gtk_combo_box_get_active( GTK_COMBO_BOX( img->sub_anim ) ) && mode )
		gtk_widget_set_sensitive( img->sub_anim_duration, TRUE );
	else
		gtk_widget_set_sensitive( img->sub_anim_duration, FALSE );

	gtk_widget_set_sensitive( img->sub_font,    (gboolean)mode );

	if ( img->current_slide && img->current_slide->pattern_filename)
	{
		gtk_widget_set_sensitive( img->sub_color,  FALSE );
		gtk_widget_set_tooltip_text( img->sub_color, _("Please delete the pattern to choose the color") );
	}
	else
		gtk_widget_set_sensitive( img->sub_color,   (gboolean)mode );

    gtk_widget_set_sensitive( img->sub_brdr_color, (gboolean)mode );
	gtk_widget_set_sensitive( img->sub_bgcolor, (gboolean)mode );
	gtk_widget_set_sensitive( img->sub_border_color, (gboolean)mode );
	gtk_widget_set_sensitive( img->pattern_image, (gboolean)mode );
	gtk_widget_set_sensitive( img->border_top, (gboolean)mode );
	gtk_widget_set_sensitive( img->border_bottom, (gboolean)mode );
	gtk_widget_set_sensitive( img->sub_border_width, (gboolean)mode );
	gtk_widget_set_sensitive( img->sub_anim,    (gboolean)mode );
	gtk_widget_set_sensitive( img->sub_posX,     (gboolean)mode );
	gtk_widget_set_sensitive( img->sub_posY,     (gboolean)mode );
	gtk_widget_set_sensitive( img->sub_angle,    (gboolean)mode );
	gtk_widget_set_sensitive( img->x_justify,    (gboolean)mode );
	gtk_widget_set_sensitive( img->y_justify,    (gboolean)mode );
	gtk_widget_set_sensitive( img->reset_angle,    (gboolean)mode );
}

void
img_update_sub_properties( img_window_struct *img,
						   TextAnimationFunc  UNUSED(anim),
						   gint               anim_id,
						   gdouble            anim_duration,
						   const gchar       *desc,
						   gdouble           *color,
						   gdouble           *brdr_color,
						   gdouble           *bg_color,
						   gdouble           *border_color,
						   gboolean			top_border,
						   gboolean			bottom_border,
						   gint	             border_width,
						   gint	             alignment)
{
	GList        *selected,
				 *tmp;
	GtkTreeIter   iter;
	GtkTreeModel *model;

	/* Get all selected slides */
	selected = gtk_icon_view_get_selected_items(
					GTK_ICON_VIEW( img->active_icon ) );
	if( ! selected )
		return;

	model = GTK_TREE_MODEL( img->thumbnail_model );

	for( tmp = selected; tmp; tmp = g_list_next( tmp ) )
	{
		slide_struct *slide;

		gtk_tree_model_get_iter( model, &iter, (GtkTreePath *)tmp->data );
		gtk_tree_model_get( model, &iter, 1, &slide, -1 );
		img_set_slide_text_info( slide, NULL, NULL, NULL, img->current_slide->pattern_filename,
								 anim_id, anim_duration,	img->current_slide->posX,
															img->current_slide->posY, 
															img->current_slide->subtitle_angle,
								 desc, color, brdr_color, bg_color, border_color, top_border, bottom_border, border_width, alignment, img );
	}

	GList *node9;
	for(node9 = selected;node9 != NULL;node9 = node9->next) {
		gtk_tree_path_free(node9->data);
	}
	g_list_free( selected );
}

static void
img_toggle_mode( GtkCheckMenuItem  *item,
				 img_window_struct *img )
{
	gint mode;
	mode = ( gtk_check_menu_item_get_active( item ) ? 0 : 1 );

	img_switch_mode( img, mode );
}

void
img_switch_mode( img_window_struct *img,
				 gint               mode )
{
	GtkIconView *from,      /* Iconviews for selection synchronization */
				*to;
	GList       *selection, /* Selection to be copied from 'from' to 'to' */
				*tmp;       /* Iterator */

	if( img->mode == mode )
		return;

	img->mode = mode;

	gtk_widget_hide( img->active_icon );
	switch( mode )
	{
		case 0: /* Preview mode */
			gtk_widget_hide( img->over_root );
			gtk_widget_show( img->prev_root );
			gtk_widget_show( img->thum_root );
			img->active_icon = img->thumbnail_iconview;
			from = GTK_ICON_VIEW( img->over_icon );
			break;

		case 1: /* Overview mode */
			gtk_widget_hide( img->prev_root );
			gtk_widget_hide( img->thum_root );
			gtk_widget_show( img->over_root );
			img->active_icon = img->over_icon;
			from = GTK_ICON_VIEW( img->thumbnail_iconview );
			break;
		default: /* Impossible */
			g_assert(FALSE);
			return;
	}
	gtk_widget_show( img->active_icon );
	to = GTK_ICON_VIEW( img->active_icon );

	/* Synchronize selections */
	selection = gtk_icon_view_get_selected_items( from );
	if( ! selection )
	{
		gtk_icon_view_unselect_all( to );
		return;
	}

	g_signal_handlers_block_by_func( from,
									 img_iconview_selection_changed, img );
	g_signal_handlers_block_by_func( to,
									 img_iconview_selection_changed, img );

	gtk_icon_view_unselect_all( to );
	for( tmp = g_list_next( selection ); tmp; tmp = g_list_next( tmp ) )
	{
		GtkTreePath *path = (GtkTreePath *)tmp->data;
		gtk_icon_view_select_path( to, path );
		gtk_tree_path_free( path );
	}

	g_signal_handlers_unblock_by_func( from,
									   img_iconview_selection_changed, img );
	g_signal_handlers_unblock_by_func( to,
									   img_iconview_selection_changed, img );

	gtk_icon_view_select_path( to, (GtkTreePath *)selection->data );
	gtk_icon_view_set_cursor( to, (GtkTreePath *)selection->data, NULL, FALSE );
	gtk_tree_path_free( (GtkTreePath *)selection->data );

	g_list_free( selection );
}

static void img_report_slides_transitions(img_window_struct *img)
{
	static GtkWidget *viewport;
	GtkWidget        *label;
	GHashTable       *trans_hash;
	GList            *values,
					 *tmp;
	GtkTreeModel     *model;
	GtkTreeIter       iter;
	gboolean          flag;
	gint              i;

#define GIP( val ) GINT_TO_POINTER( ( val ) )
#define GPI( val ) GPOINTER_TO_INT( ( val ) )

	if (img->report_dialog == NULL)
	{
		GtkWidget *vbox, *swindow;

		img->report_dialog = gtk_dialog_new_with_buttons(
					_("Slides Transitions Report Dialog"),
					GTK_WINDOW( img->photeko_window ),
					GTK_DIALOG_DESTROY_WITH_PARENT,
					"_Close", GTK_RESPONSE_ACCEPT,
					NULL );
		gtk_container_set_border_width( GTK_CONTAINER( img->report_dialog ),
										10 );		
		gtk_window_set_default_size( GTK_WINDOW( img->report_dialog ),
									 480, 370 );
		gtk_window_set_modal( GTK_WINDOW( img->report_dialog ), FALSE );

		g_signal_connect( G_OBJECT( img->report_dialog ), "close-request",
						  G_CALLBACK( gtk_widget_hide_on_delete ), NULL );
		g_signal_connect( G_OBJECT( img->report_dialog ), "response",
						  G_CALLBACK( gtk_widget_hide_on_delete ), NULL );

		vbox = gtk_dialog_get_content_area( GTK_DIALOG( img->report_dialog ) );
		swindow = gtk_scrolled_window_new( NULL, NULL );
		gtk_scrolled_window_set_policy( GTK_SCROLLED_WINDOW( swindow ),
										GTK_POLICY_AUTOMATIC,
										GTK_POLICY_AUTOMATIC);
		gtk_box_pack_start( GTK_BOX( vbox ), swindow, TRUE, TRUE, 0 );

		viewport = gtk_viewport_new( NULL, NULL );
		gtk_viewport_set_shadow_type( GTK_VIEWPORT( viewport ),
									  GTK_SHADOW_NONE);
		gtk_container_add( GTK_CONTAINER( swindow ), viewport );
	}

	/* Delete previous shown rows */
	if( img->vbox_slide_report_rows )
	{
		gtk_widget_destroy( img->vbox_slide_report_rows );
		img->vbox_slide_report_rows = NULL;
	}

	model = GTK_TREE_MODEL(img->thumbnail_model);
	if( gtk_tree_model_get_iter_first( model, &iter ) == 0)
		return;

	/* Hash table is used only for quick way of accessing transition info.
	 * Information is stored inside array of 3 gpointers */
	trans_hash = g_hash_table_new( g_direct_hash, NULL );

	for( flag = TRUE, i = 0;
		 flag;
		 flag = gtk_tree_model_iter_next( model, &iter ), i++ )
	{
		slide_struct *slide;
		gpointer     *info;

		gtk_tree_model_get( model, &iter, 1, &slide, -1 );
		if( slide->transition_id < 1 )
			continue;

		info = g_hash_table_lookup( trans_hash, GIP( slide->transition_id ) );
		if( ! info )
		{
			/* Create new info element */
			info = g_slice_alloc0( sizeof( gpointer ) * 3 );
			info[0] = GIP( slide->transition_id );
			g_hash_table_insert( trans_hash, GIP( slide->transition_id ),
											 info );
		}

		/* Increment counter */
		info[1] = GIP( GPI( info[1] ) + 1 );

		/* Append another element to glist */
		info[2] = g_list_append( (GList *)info[2], GIP( i ) );
	}

	/* Set the vertical box container that was previously
	 * destroyed so to allow update in real time */
	img->vbox_slide_report_rows = gtk_box_new(GTK_ORIENTATION_VERTICAL,
						  15);
	gtk_container_add( GTK_CONTAINER( viewport ), img->vbox_slide_report_rows );

	label = gtk_label_new( _("\n<span weight='bold'>Note:</span>\n\n"
							 "Slides whose transition is applied only once are "
							 "not shown here.\n"
							 "Click on the slide to have Photeko "
							 "automatically select it." ) );
	gtk_label_set_xalign(GTK_LABEL(label), 0.0);
	gtk_label_set_yalign(GTK_LABEL(label), 0.5);
	gtk_label_set_use_markup( GTK_LABEL( label ), TRUE );
	gtk_box_pack_start( GTK_BOX( img->vbox_slide_report_rows ), label,
						FALSE, FALSE, 0);

	/* Get information and free hash table */
	values = g_hash_table_get_values( trans_hash );
	g_hash_table_destroy( trans_hash );

	/* Sort values list here */
	values = g_list_sort( values, img_sort_report_transitions );

	/* Display results */
	for( tmp = values; tmp; tmp = g_list_next( tmp ) )
	{
		gpointer *info = tmp->data;

		if( GPI( info[1] ) > 1 )
		{
			GList     *tmp1;
			GtkWidget *hbox_rows,
					  *frame,
					  *image,
					  *nr_label;
			gchar     *filename,
					  *nr;

			hbox_rows = gtk_box_new(GTK_ORIENTATION_HORIZONTAL,
						15);
			gtk_box_pack_start( GTK_BOX( img->vbox_slide_report_rows ),
								hbox_rows, FALSE, FALSE, 0 );

			frame = gtk_frame_new( NULL );
			gtk_frame_set_shadow_type( GTK_FRAME( frame ), GTK_SHADOW_NONE );
			gtk_box_pack_start( GTK_BOX( hbox_rows ), frame, FALSE, FALSE, 0 );

#if PLUGINS_INSTALLED
			filename =
				g_strdup_printf( "%s/photeko/pixmaps/photeko-%d.png",
								 DATADIR, GPI( info[0] ) );
#else /* PLUGINS_INSTALLED */
			filename =
				g_strdup_printf( "./pixmaps/photeko-%d.png",
								 GPI( info[0] ) );
#endif
			image = gtk_image_new_from_file( filename );
			g_free( filename );
			gtk_container_add( GTK_CONTAINER( frame ), image );

			nr = g_strdup_printf( "(%d)", GPI( info[1] ) );
			nr_label = gtk_label_new( nr );
			gtk_box_pack_start( GTK_BOX( hbox_rows ), nr_label,
								FALSE, FALSE, 0 );
			g_free( nr );

			for( tmp1 = (GList *)info[2]; tmp1; tmp1 = g_list_next( tmp1 ) )
			{
				GtkWidget   *button,
							*image;
				GdkPixbuf   *pixbuf;
				GtkTreePath *path;
				GtkTreeIter  iter;

				path = gtk_tree_path_new_from_indices( GPI( tmp1->data ), -1 );
				gtk_tree_model_get_iter( model, &iter, path );
				gtk_tree_path_free( path );

				gtk_tree_model_get( model, &iter, 0, &pixbuf, -1 );

				button = gtk_button_new();
				g_object_set_data( G_OBJECT( button ), "index", tmp1->data );
				g_signal_connect( G_OBJECT( button ), "clicked",
								  G_CALLBACK( img_select_slide_from_slide_report_dialog ), img );
				gtk_box_pack_start( GTK_BOX( hbox_rows ), button,
									FALSE, FALSE, 0 );

				image = gtk_image_new_from_pixbuf( pixbuf );
				g_object_unref( G_OBJECT( pixbuf ) );
				gtk_container_add( GTK_CONTAINER( button ), image );
			}
		}
		g_list_free( (GList *)info[2] );
		g_slice_free1( sizeof( gpointer ) * 3, info );
	}

	if( gtk_widget_get_visible( img->report_dialog ) )
		gtk_widget_show_all( img->report_dialog );

#undef GIP
#undef GPI
}

static void img_select_slide_from_slide_report_dialog(GtkButton *button, img_window_struct *img)
{
	GtkTreePath *path;
	gint slide = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "index"));

	gtk_icon_view_unselect_all(GTK_ICON_VIEW (img->active_icon));
	path = gtk_tree_path_new_from_indices(slide, -1);
	gtk_icon_view_set_cursor (GTK_ICON_VIEW (img->active_icon), path, NULL, FALSE);
	gtk_icon_view_select_path (GTK_ICON_VIEW (img->active_icon), path);
	gtk_icon_view_scroll_to_path (GTK_ICON_VIEW (img->active_icon), path, FALSE, 0, 0);
	gtk_tree_path_free (path);
}

static void img_show_slides_report_dialog(GtkMenuItem * UNUSED(item), img_window_struct *img)
{
	img_report_slides_transitions(img);
	gtk_widget_show_all(img->report_dialog);
}

static gint
img_sort_report_transitions( gconstpointer a,
							 gconstpointer b )
{
	gint val_a = GPOINTER_TO_INT( ( (gpointer *)a )[1] ),
		 val_b = GPOINTER_TO_INT( ( (gpointer *)b )[1] );

	return( val_a - val_b );
}

static void
img_toggle_frame_rate( GtkCheckMenuItem  *item,
					   img_window_struct *img )
{
	gpointer tmp;

	if( ! gtk_check_menu_item_get_active( item ) )
		return;

	tmp = g_object_get_data( G_OBJECT( item ), "index" );
	img->preview_fps = GPOINTER_TO_INT( tmp );
}

