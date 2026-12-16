/*
 *  Copyright (c) 2009 Giuseppe Torelli <colossus73@gmail.com>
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

#include "new_slideshow.h"
#include "video_formats.h"
#include "category.h"
#include "template.h"
#include "transition-picker.h"

/* ****************************************************************************
 * Local declarations
 * ************************************************************************* */
static void
img_update_thumbs( img_window_struct *img );

static void
img_update_current_slide( img_window_struct *img );

static void img_video_format_changed (GtkComboBox *combo, img_window_struct *img);
static void img_video_size_changed (GtkComboBox *combo, img_window_struct *img);

/* ****************************************************************************
 * "Where will you publish?" presets
 *
 * Indexes refer to video_format_list (see video_formats.c): format 0 is
 * MP4 H.264, 1 is WebM, 3 is VOB. Sizes, fps and quality are indexes into
 * that format's lists.
 * ************************************************************************* */
typedef struct {
	const gchar *name;
	gint format, size, fps, quality;
	gint cats;                 /* IMG_CATM_* masks */
} ImgPreset;

static const ImgPreset img_presets[] = {
	{ N_("YouTube / general video - Full HD 16:9"),               0, 0, 2, 1, IMG_CATM_ALL },
	{ N_("YouTube 4K - Ultra HD 16:9"),                           0, 1, 2, 0, IMG_CATM_SOCIAL | IMG_CATM_PERSONAL },
	{ N_("Reels, TikTok, YouTube Shorts - vertical 9:16"),        0, 3, 2, 1, IMG_CATM_SOCIAL },
	{ N_("WhatsApp status, Stories - vertical 9:16"),             0, 4, 2, 2, IMG_CATM_SOCIAL | IMG_CATM_PERSONAL },
	{ N_("Instagram feed - portrait 4:5"),                        0, 5, 2, 1, IMG_CATM_SOCIAL },
	{ N_("Square post 1:1 (Instagram, Facebook, LinkedIn)"),      0, 6, 2, 1, IMG_CATM_SOCIAL | IMG_CATM_PERSONAL },
	{ N_("Class or academic presentation - HD 720p"),             0, 2, 2, 1, IMG_CATM_ACADEMIC },
	{ N_("Web / Moodle / Wikipedia - WebM"),                      1, 2, 2, 1, IMG_CATM_ACADEMIC },
	{ N_("E-mail or chat - small file 480p"),                     0, 7, 2, 2, IMG_CATM_ACADEMIC | IMG_CATM_PERSONAL },
	{ N_("DVD player (VOB, PAL 4:3)"),                            3, 0, 0, -1, IMG_CATM_PERSONAL },
	{ NULL, 0, 0, 0, 0, 0 }
};
#define IMG_N_PRESETS ( (gint)G_N_ELEMENTS( img_presets ) - 1 )

static gboolean       img_applying_preset = FALSE;
static GtkWidget     *img_preset_combo    = NULL;
static GtkWidget     *img_summary_label   = NULL;
static GtkWidget     *img_advanced_expander = NULL;
static GtkWidget     *img_cat_combo = NULL, *img_cat_hint_label = NULL;
static gint           img_dlg_cat = IMG_CAT_SOCIAL;
/* preset index shown in each row of the destination list (last row = custom) */
static gint           img_row_preset[16];
static gint           img_rows = 0;

static gboolean
img_preset_in_category( gint preset, gint cat )
{
	return( cat == IMG_CAT_ALL || ( img_presets[preset].cats & ( 1 << cat ) ) );
}

static void
img_fill_presets( gint cat )
{
	GtkListStore *ps = GTK_LIST_STORE( gtk_combo_box_get_model( GTK_COMBO_BOX( img_preset_combo ) ) );
	GtkTreeIter   pit;
	gint          i;

	gtk_list_store_clear( ps );
	img_rows = 0;
	for( i = 0; i < IMG_N_PRESETS; i++ )
	{
		if( ! img_preset_in_category( i, cat ) )
			continue;
		gtk_list_store_append( ps, &pit );
		gtk_list_store_set( ps, &pit, 0, gettext( img_presets[i].name ), -1 );
		img_row_preset[img_rows++] = i;
	}
	gtk_list_store_append( ps, &pit );
	gtk_list_store_set( ps, &pit, 0, _("Custom (see advanced settings)"), -1 );
	img_row_preset[img_rows++] = IMG_N_PRESETS;
}

static gint
img_row_of_preset( gint preset )
{
	gint r;
	for( r = 0; r < img_rows; r++ )
		if( img_row_preset[r] == preset )
			return( r );
	return( img_rows - 1 );      /* not offered in this category: custom */
}

static void
img_update_summary( img_window_struct *img )
{
	gint f = gtk_combo_box_get_active( GTK_COMBO_BOX( img->video_format_combo ) );
	gint s = gtk_combo_box_get_active( GTK_COMBO_BOX( img->video_size_combo ) );
	gint r = gtk_combo_box_get_active( GTK_COMBO_BOX( img->fps_combo ) );
	gchar *txt;

	if( f < 0 || s < 0 || r < 0 )
		return;
	txt = g_strdup_printf( "%s  \xc2\xb7  %d \xc3\x97 %d  \xc2\xb7  %s fps",
		gettext( video_format_list[f].name ),
		video_format_list[f].sizelist[s].x,
		video_format_list[f].sizelist[s].y,
		video_format_list[f].fps_list[r].name );
	gtk_label_set_text( GTK_LABEL( img_summary_label ), txt );
	g_free( txt );
}

static gint
img_find_matching_preset( img_window_struct *img )
{
	gint f = gtk_combo_box_get_active( GTK_COMBO_BOX( img->video_format_combo ) );
	gint s = gtk_combo_box_get_active( GTK_COMBO_BOX( img->video_size_combo ) );
	gint r = gtk_combo_box_get_active( GTK_COMBO_BOX( img->fps_combo ) );
	gint q = gtk_combo_box_get_active( GTK_COMBO_BOX( img->bitrate_combo ) );
	gint i;

	for( i = 0; i < IMG_N_PRESETS; i++ )
		if( img_presets[i].format == f && img_presets[i].size == s &&
			img_presets[i].fps == r &&
			( img_presets[i].quality == q || img_presets[i].quality < 0 ) )
			return( i );
	return( IMG_N_PRESETS );   /* "Custom" is the last entry */
}

static void
img_preset_changed( GtkComboBox *combo, img_window_struct *img )
{
	gint row = gtk_combo_box_get_active( combo );
	gint i;

	if( img_applying_preset || row < 0 || row >= img_rows )
		return;
	i = img_row_preset[row];
	if( i >= IMG_N_PRESETS )
		return;

	img_applying_preset = TRUE;
	gtk_combo_box_set_active( GTK_COMBO_BOX( img->video_format_combo ), img_presets[i].format );
	gtk_combo_box_set_active( GTK_COMBO_BOX( img->video_size_combo ),   img_presets[i].size );
	gtk_combo_box_set_active( GTK_COMBO_BOX( img->fps_combo ),          img_presets[i].fps );
	if( img_presets[i].quality >= 0 )
		gtk_combo_box_set_active( GTK_COMBO_BOX( img->bitrate_combo ), img_presets[i].quality );
	img_applying_preset = FALSE;
	img_update_summary( img );
}

gint img_preset_count( void ) { return( IMG_N_PRESETS ); }
const gchar *img_preset_name( gint i ) { return( gettext( img_presets[i].name ) ); }
gint img_preset_cats( gint i ) { return( img_presets[i].cats ); }

void
img_preset_summary( gint i, gchar **out )
{
	const struct video_format *vf = &video_format_list[img_presets[i].format];

	*out = g_strdup_printf( "%d \xc3\x97 %d  \xc2\xb7  %s fps",
		vf->sizelist[img_presets[i].size].x, vf->sizelist[img_presets[i].size].y,
		vf->fps_list[img_presets[i].fps].name );
}

/* Sets the project's format from a preset, without opening any dialog */
void
img_apply_preset( img_window_struct *img, gint i )
{
	const ImgPreset *p = &img_presets[i];
	const struct video_format *vf = &video_format_list[p->format];

	img->video_format_index = p->format;
	img->video_size[0] = vf->sizelist[p->size].x;
	img->video_size[1] = vf->sizelist[p->size].y;
	img->video_ratio = (gdouble)img->video_size[0] / img->video_size[1];
	img->aspect_ratio_index = 0;
	img->fps_index = p->fps;
	if( p->quality >= 0 )
		img->bitrate_index = p->quality;
	img->export_fps = (gdouble)vf->fps_list[p->fps].numerator / vf->fps_list[p->fps].denominator;
	img_image_area_update_size( img );
}

/* Anything changed by hand in the advanced section: show the matching preset
 * (or "Custom") */
static void
img_advanced_changed( GtkComboBox *UNUSED(combo), img_window_struct *img )
{
	if( img_applying_preset || ! img_preset_combo )
		return;
	img_applying_preset = TRUE;
	gtk_combo_box_set_active( GTK_COMBO_BOX( img_preset_combo ),
							  img_row_of_preset( img_find_matching_preset( img ) ) );
	img_applying_preset = FALSE;
	img_update_summary( img );
}

/* "What kind of video?" changed: offer only the matching destinations */
static void
img_category_changed( GtkComboBox *combo, img_window_struct *img )
{
	gint cat = gtk_combo_box_get_active( combo );
	gint m;

	if( cat < 0 )
		return;
	img_dlg_cat = cat;
	gtk_label_set_text( GTK_LABEL( img_cat_hint_label ), img_category_hint( cat ) );

	m = img_find_matching_preset( img );
	img_applying_preset = TRUE;
	img_fill_presets( cat );
	gtk_combo_box_set_active( GTK_COMBO_BOX( img_preset_combo ), img_row_of_preset( m ) );
	img_applying_preset = FALSE;
	if( m == IMG_N_PRESETS || ! img_preset_in_category( m, cat ) )
	{
		/* current settings do not suit this kind of video: pick the first suggestion */
		if( img_rows > 1 )
			gtk_combo_box_set_active( GTK_COMBO_BOX( img_preset_combo ), 0 );
	}
	else
		gtk_expander_set_expanded( GTK_EXPANDER( img_advanced_expander ), FALSE );
	img_update_summary( img );
}

/* ****************************************************************************
 * Public API
 * ************************************************************************* */
void img_new_slideshow_settings_dialog(img_window_struct *img, gboolean flag)
{
	GtkWidget *dialog1;
	GtkWidget *dialog_vbox1;
	GtkWidget *vbox1;
	GtkWidget *main_frame;
	GtkWidget *vbox_frame1;
	GtkWidget *ex_vbox;
	GtkWidget *ex_hbox;
	GtkWidget *frame3;
	GtkWidget *label_frame3;
	GtkWidget *distort_button;
	GtkWidget *bg_button;
	GtkWidget *bg_label;
	GdkColor   color;
	GtkWidget *label;
	gint       response;
    gint       i;
	gchar     *string;
    GtkTreeIter   iter;
    GtkListStore *store;
    GtkWidget   *table;

	/* Display propert title depending on the callback that is calling this function. */
	string = ( flag ? _("Project properties") : _("Create a new slideshow") );
	dialog1 = gtk_dialog_new_with_buttons( string,
										GTK_WINDOW(img->photeko_window),
										GTK_DIALOG_DESTROY_WITH_PARENT,
										_("_Cancel"), GTK_RESPONSE_CANCEL,
										_("_OK"), GTK_RESPONSE_ACCEPT, NULL);

	gtk_window_set_default_size(GTK_WINDOW(dialog1),520,-1);

	dialog_vbox1 = gtk_dialog_get_content_area( GTK_DIALOG( dialog1 ) );
	vbox1 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
	gtk_container_set_border_width (GTK_CONTAINER (vbox1), 5);
	gtk_box_pack_start (GTK_BOX (dialog_vbox1), vbox1, TRUE, TRUE, 0);

	main_frame = gtk_frame_new (NULL);
	gtk_box_pack_start (GTK_BOX (vbox1), main_frame, TRUE, TRUE, 0);
	gtk_frame_set_shadow_type (GTK_FRAME (main_frame), GTK_SHADOW_IN);

	label = gtk_label_new (_("<b>Slideshow Settings</b>"));
	gtk_frame_set_label_widget (GTK_FRAME (main_frame), label);
	gtk_label_set_use_markup (GTK_LABEL (label), TRUE);

    vbox_frame1 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_add(GTK_CONTAINER(main_frame), vbox_frame1);
    gtk_widget_set_halign(GTK_WIDGET(vbox_frame1), GTK_ALIGN_FILL);
    gtk_widget_set_margin_top(GTK_WIDGET(vbox_frame1), 5);
    gtk_widget_set_margin_bottom(GTK_WIDGET(vbox_frame1), 15);
    gtk_widget_set_margin_start(GTK_WIDGET(vbox_frame1), 10);
    gtk_widget_set_margin_end(GTK_WIDGET(vbox_frame1), 10);

    {
        GtkWidget *cl = gtk_label_new( _("<b>What kind of video are you making?</b>") );
        gtk_label_set_use_markup( GTK_LABEL( cl ), TRUE );
        gtk_label_set_xalign( GTK_LABEL( cl ), 0 );
        gtk_box_pack_start( GTK_BOX( vbox_frame1 ), cl, FALSE, FALSE, 0 );

        img_cat_combo = _gtk_combo_box_new_text( FALSE );
        for( i = 0; i < IMG_CAT_COUNT; i++ )
        {
            GtkTreeIter cit;
            GtkListStore *cs = GTK_LIST_STORE( gtk_combo_box_get_model( GTK_COMBO_BOX( img_cat_combo ) ) );
            gtk_list_store_append( cs, &cit );
            gtk_list_store_set( cs, &cit, 0, img_category_name( i ), -1 );
        }
        gtk_box_pack_start( GTK_BOX( vbox_frame1 ), img_cat_combo, FALSE, FALSE, 0 );
        img_cat_hint_label = gtk_label_new( "" );
        gtk_label_set_xalign( GTK_LABEL( img_cat_hint_label ), 0 );
        gtk_label_set_wrap( GTK_LABEL( img_cat_hint_label ), TRUE );
        gtk_widget_add_css_class( img_cat_hint_label, "dim-label" );
        gtk_box_pack_start( GTK_BOX( vbox_frame1 ), img_cat_hint_label, FALSE, FALSE, 0 );
    }

    {
        GtkWidget *pl = gtk_label_new( _("<b>Where will you publish this video?</b>") );
        gtk_label_set_use_markup( GTK_LABEL( pl ), TRUE );
        gtk_label_set_xalign( GTK_LABEL( pl ), 0 );
        gtk_box_pack_start( GTK_BOX( vbox_frame1 ), pl, FALSE, FALSE, 0 );

        img_preset_combo = _gtk_combo_box_new_text( FALSE );
        img_dlg_cat = img_category_get();
        img_fill_presets( img_dlg_cat );
        gtk_box_pack_start( GTK_BOX( vbox_frame1 ), img_preset_combo, FALSE, FALSE, 0 );

        img_summary_label = gtk_label_new( "" );
        gtk_label_set_xalign( GTK_LABEL( img_summary_label ), 0 );
        gtk_widget_add_css_class( img_summary_label, "dim-label" );
        gtk_box_pack_start( GTK_BOX( vbox_frame1 ), img_summary_label, FALSE, FALSE, 0 );
    }

    table = gtk_table_new(5, 2, FALSE);
    /* The table goes inside the "Advanced" expander, created below */

    /* Video Format */
    label = gtk_label_new (_("Video Format:"));
    gtk_label_set_xalign(GTK_LABEL(label), 0);
    gtk_label_set_yalign(GTK_LABEL(label), 0.5);
    gtk_table_attach(GTK_TABLE(table), label, 0, 1, 0, 1,
                              GTK_EXPAND | GTK_FILL, GTK_EXPAND | GTK_FILL, 2, 2);

    img->video_format_combo = _gtk_combo_box_new_text(FALSE);
    gtk_table_attach(GTK_TABLE(table), img->video_format_combo, 1, 2, 0, 1,
                              GTK_EXPAND | GTK_FILL, GTK_EXPAND | GTK_FILL, 0, 2);
    store = GTK_LIST_STORE( gtk_combo_box_get_model(GTK_COMBO_BOX( img->video_format_combo ) ) );
    i = 0;
    while (video_format_list[i].name != NULL) {
        gtk_list_store_append( store, &iter );
        gtk_list_store_set( store, &iter, 0, gettext(video_format_list[i].name), -1 );
        i++;
	}
    /* Fill combobox depending on selected video format */
    g_signal_connect (G_OBJECT (img->video_format_combo), "changed", G_CALLBACK (img_video_format_changed),img);

	/* Video Size */
    label = gtk_label_new (_("Video Size:"));
    gtk_label_set_xalign(GTK_LABEL(label), 0);
    gtk_label_set_yalign(GTK_LABEL(label), 0.5);
    gtk_table_attach(GTK_TABLE(table), label, 0, 1, 1, 2,
                              GTK_EXPAND | GTK_FILL, GTK_EXPAND | GTK_FILL, 2, 2);

    img->video_size_combo = _gtk_combo_box_new_text(FALSE);
    gtk_table_attach(GTK_TABLE(table), img->video_size_combo, 1, 2, 1, 2,
                              GTK_EXPAND | GTK_FILL, GTK_EXPAND | GTK_FILL, 0, 2);
    /* Preset other parameters depending on selected size */
    g_signal_connect (G_OBJECT (img->video_size_combo), "changed", G_CALLBACK (img_video_size_changed),img);

    /* FPS */
    label = gtk_label_new( _("Frames per Second (FPS):") );
    gtk_label_set_xalign(GTK_LABEL(label), 0);
    gtk_label_set_yalign(GTK_LABEL(label), 0.5);
    gtk_table_attach(GTK_TABLE(table), label, 0, 1, 2, 3,
                              GTK_EXPAND | GTK_FILL, GTK_EXPAND | GTK_FILL, 2, 2);

    img->fps_combo = _gtk_combo_box_new_text(FALSE);
    gtk_table_attach(GTK_TABLE(table), img->fps_combo, 1, 2, 2, 3,
                              GTK_EXPAND | GTK_FILL, GTK_EXPAND | GTK_FILL, 0, 2);

    /* Aspect Ratio */
    label = gtk_label_new( _("Television Format:") );
    gtk_label_set_xalign(GTK_LABEL(label), 0);
    gtk_label_set_yalign(GTK_LABEL(label), 0.5);
    gtk_table_attach(GTK_TABLE(table), label, 0, 1, 3, 4,
                              GTK_EXPAND | GTK_FILL, GTK_EXPAND | GTK_FILL, 2, 2);

    img->aspect_ratio_combo = _gtk_combo_box_new_text(FALSE);
    gtk_table_attach(GTK_TABLE(table), img->aspect_ratio_combo, 1, 2, 3, 4,
                              GTK_EXPAND | GTK_FILL, GTK_EXPAND | GTK_FILL, 0, 2);

    /* Bitrate */
    label = gtk_label_new( _("Quality / Bitrate:") );
    gtk_label_set_xalign(GTK_LABEL(label), 0);
    gtk_label_set_yalign(GTK_LABEL(label), 0.5);
    gtk_table_attach(GTK_TABLE(table), label, 0, 1, 4, 5,
                              GTK_EXPAND | GTK_FILL, GTK_EXPAND | GTK_FILL, 2, 2);

    img->bitrate_combo = _gtk_combo_box_new_text(FALSE);
    gtk_table_attach(GTK_TABLE(table), img->bitrate_combo, 1, 2, 4, 5,
                              GTK_EXPAND | GTK_FILL, GTK_EXPAND | GTK_FILL, 0, 2);

	/* Advanced Settings */

	frame3 = gtk_frame_new( NULL );
	gtk_box_pack_start (GTK_BOX (vbox_frame1), frame3, TRUE, TRUE, 0);
	gtk_frame_set_shadow_type (GTK_FRAME (frame3), GTK_SHADOW_IN);

	label_frame3 = gtk_label_new (_("<b>Options</b>"));
	gtk_frame_set_label_widget (GTK_FRAME (frame3), label_frame3);
	gtk_label_set_use_markup (GTK_LABEL (label_frame3), TRUE);

	ex_vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
	gtk_container_add(GTK_CONTAINER(frame3), ex_vbox);
	gtk_widget_set_halign(GTK_WIDGET(ex_vbox), GTK_ALIGN_FILL);
	gtk_widget_set_margin_top(GTK_WIDGET(ex_vbox), 5);
	gtk_widget_set_margin_bottom(GTK_WIDGET(ex_vbox), 5);
	gtk_widget_set_margin_start(GTK_WIDGET(ex_vbox), 5);
	gtk_widget_set_margin_end(GTK_WIDGET(ex_vbox), 5);

	distort_button = gtk_check_button_new_with_label( _("Rescale images to fit desired aspect ratio") );
	gtk_box_pack_start( GTK_BOX( ex_vbox ), distort_button, FALSE, FALSE, 0 );

	img->blur_background_checkbox = gtk_check_button_new_with_label( _("Blurred background for photos that do not fill the frame") );
	gtk_box_pack_start( GTK_BOX( ex_vbox ), img->blur_background_checkbox, FALSE, FALSE, 0 );

	img->normalize_audio_checkbox = gtk_check_button_new_with_label( _("Normalize audio loudness (even volume on every platform)") );
	gtk_box_pack_start( GTK_BOX( ex_vbox ), img->normalize_audio_checkbox, FALSE, FALSE, 0 );

	ex_hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 5);
	gtk_box_pack_start( GTK_BOX( ex_vbox ), ex_hbox, FALSE, FALSE, 0 );

	img->bye_bye_transition_checkbox = gtk_check_button_new_with_label( _("End slideshow with blank slide") );
	gtk_box_pack_start( GTK_BOX( ex_hbox ), img->bye_bye_transition_checkbox, FALSE, FALSE, 0 );
	
	bg_label = gtk_label_new( _("Select blank slide color:") );
	gtk_box_pack_start( GTK_BOX( ex_hbox ), bg_label, TRUE, FALSE, 0 );

	color.red   = img->background_color[0] * 0xffff;
	color.green = img->background_color[1] * 0xffff;
	color.blue  = img->background_color[2] * 0xffff;
	bg_button = gtk_color_button_new_with_color( &color );
	gtk_box_pack_start( GTK_BOX( ex_hbox ), bg_button, FALSE, FALSE, 0 );
	gtk_widget_show_all(dialog_vbox1);

	gtk_widget_set_tooltip_text( img->blur_background_checkbox,
		_("Photos that do not fill the video (for example a landscape photo in a vertical video) get a blurred copy of themselves as background instead of black bars.") );
	gtk_widget_set_tooltip_text( img->normalize_audio_checkbox,
		_("Makes the sound level similar to what YouTube, Instagram and TikTok use, so your video is not too quiet or too loud.") );
	gtk_widget_set_tooltip_text( distort_button,
		_("Slightly stretches or crops photos that are almost the right shape, to avoid thin bars.") );

	/* Advanced: format, size, fps and quality (collapsed unless needed) */
	img_advanced_expander = gtk_expander_new( _("Advanced: format, size, frame rate and quality") );
	gtk_container_add( GTK_CONTAINER( img_advanced_expander ), table );
	gtk_box_pack_start( GTK_BOX( vbox_frame1 ), img_advanced_expander, FALSE, FALSE, 0 );

	/* Set parameters */
	gtk_toggle_button_set_active( GTK_TOGGLE_BUTTON( distort_button ), img->distort_images );
	gtk_toggle_button_set_active( GTK_TOGGLE_BUTTON( img->bye_bye_transition_checkbox ), img->bye_bye_transition );
	gtk_toggle_button_set_active( GTK_TOGGLE_BUTTON( img->blur_background_checkbox ), img->blur_background );
	gtk_toggle_button_set_active( GTK_TOGGLE_BUTTON( img->normalize_audio_checkbox ), img->normalize_audio );

	img_applying_preset = TRUE;
	img_set_format_options(img);
	img_applying_preset = FALSE;

	g_signal_connect( img_preset_combo, "changed", G_CALLBACK( img_preset_changed ), img );
	g_signal_connect( img->video_format_combo, "changed", G_CALLBACK( img_advanced_changed ), img );
	g_signal_connect( img->video_size_combo,   "changed", G_CALLBACK( img_advanced_changed ), img );
	g_signal_connect( img->fps_combo,          "changed", G_CALLBACK( img_advanced_changed ), img );
	g_signal_connect( img->bitrate_combo,      "changed", G_CALLBACK( img_advanced_changed ), img );

	img_applying_preset = TRUE;
	{
		gint m = img_find_matching_preset( img );
		gtk_combo_box_set_active( GTK_COMBO_BOX( img_preset_combo ), img_row_of_preset( m ) );
		gtk_combo_box_set_active( GTK_COMBO_BOX( img_cat_combo ), img_dlg_cat );
		gtk_label_set_text( GTK_LABEL( img_cat_hint_label ), img_category_hint( img_dlg_cat ) );
		g_signal_connect( img_cat_combo, "changed", G_CALLBACK( img_category_changed ), img );
		/* Open the advanced section only if nothing in the list fits */
		gtk_expander_set_expanded( GTK_EXPANDER( img_advanced_expander ), m == IMG_N_PRESETS || ! img_preset_in_category( m, img_dlg_cat ) );
	}
	img_applying_preset = FALSE;
	img_update_summary( img );

	response = gtk_dialog_run(GTK_DIALOG(dialog1));

	if (response == GTK_RESPONSE_ACCEPT)
	{
		if (! flag)
			img_close_slideshow(NULL, img);

		gboolean dist = img->distort_images;
		gboolean old_blur = img->blur_background;
		GdkColor new;
		gboolean c_dist,
				 c_color;

		/* Get distorsion settings */
		img->distort_images = 
			gtk_toggle_button_get_active( GTK_TOGGLE_BUTTON( distort_button ) );
		c_dist = ( dist ? ! img->distort_images : img->distort_images );

		img->blur_background = gtk_toggle_button_get_active( GTK_TOGGLE_BUTTON( img->blur_background_checkbox ) );
		img->normalize_audio = gtk_toggle_button_get_active( GTK_TOGGLE_BUTTON( img->normalize_audio_checkbox ) );
		img_set_blur_background( img->blur_background );
		if( old_blur != img->blur_background )
			c_dist = TRUE;   /* thumbnails must be redrawn */

		/* Get bye bye transition settings */
		img->bye_bye_transition = 
			gtk_toggle_button_get_active( GTK_TOGGLE_BUTTON( img->bye_bye_transition_checkbox) );

		/* Get format settings */
		img_get_format_options(img);

		/* Kind of video: decides which templates and transitions are offered */
		if( img_dlg_cat != img_category_get() )
		{
			img_category_set( img_dlg_cat );
			img_taint_project( img );
		}
		img_transition_picker_refresh();
		img_template_ui_update( img );

		img->video_ratio = (gdouble)img->video_size[0] / img->video_size[1];

		/* Set the max value of slide subtitles hrange scale
		* according to the new video size */
		gtk_adjustment_set_upper( img->sub_posX_adj, (gdouble)img->video_size[0]);
		gtk_adjustment_set_upper( img->sub_posY_adj, (gdouble)img->video_size[1]);
	
		/* Get color settings */
		gtk_color_button_get_color( GTK_COLOR_BUTTON( bg_button ), &new );
		img->background_color[0] = (gdouble)new.red   / 0xffff;
		img->background_color[1] = (gdouble)new.green / 0xffff;
		img->background_color[2] = (gdouble)new.blue  / 0xffff;
		c_color = ( color.red   != new.red   ) ||
				  ( color.green != new.green ) ||
				  ( color.blue  != new.blue  );

		/* Update display properly */
		if( c_dist || c_color )
		{
			/* Update thumbnails */
			img_update_thumbs( img );

			/* Update display of currently selected image */
			img_update_current_slide( img );

			/* Set indicator that project should be saved */
			img_taint_project(img);
		}
		
		/* Adjust zoom level */
        img_zoom_fit(NULL, img);
	}

	/* Destroy dialog */
	gtk_widget_destroy(dialog1);
}


/* ****************************************************************************
 * Local definitions
 * ************************************************************************* */
static void
img_update_thumbs( img_window_struct *img )
{
	gboolean      next;
	GtkTreeIter   iter;
	GtkListStore *store = img->thumbnail_model;
	GtkTreeModel *model = GTK_TREE_MODEL( store );

	for( next = gtk_tree_model_get_iter_first( model, &iter );
		 next;
		 next = gtk_tree_model_iter_next( model, &iter ) )
	{
		slide_struct *slide;
		GdkPixbuf    *pix;

		gtk_tree_model_get( model, &iter, 1, &slide, -1 );
		if( img_scale_image( slide->p_filename, img->video_ratio, 88, 0,
							 img->distort_images, img->background_color,
							 &pix, NULL ) )
		{
			gtk_list_store_set( store, &iter, 0, pix, -1 );
			g_object_unref( G_OBJECT( pix ) );
		}
	}
}

static void
img_update_current_slide( img_window_struct *img )
{
	if( ! img->current_slide )
		return;

	cairo_surface_destroy( img->current_image );
	img_scale_image( img->current_slide->p_filename, img->video_ratio,
					 0, img->video_size[1], img->distort_images,
					 img->background_color, NULL, &img->current_image );
	gtk_widget_queue_draw( img->image_area );
}

static void img_video_format_changed (GtkComboBox *combo, img_window_struct *img)
{
	GtkTreeIter   iter;
	GtkListStore *store;
    gint          video_format, i;

	video_format = gtk_combo_box_get_active(combo);

    /* Video size */
    store = GTK_LIST_STORE( gtk_combo_box_get_model(GTK_COMBO_BOX( img->video_size_combo ) ) );
    gtk_list_store_clear(store);
    i = 0;
    while (video_format_list[video_format].sizelist[i].name != NULL) {
        gtk_list_store_append (store, &iter );
		gtk_list_store_set (store, &iter, 0,
                            video_format_list[video_format].sizelist[i].name, -1 );
        i++;
	}
	/* Combo is set to default size at the end because it triggers img_video_size_changed */

    /* Aspect Ratio */
    if (video_format_list[video_format].aspect_ratio_list == NULL)
    {
        gtk_widget_set_sensitive(img->aspect_ratio_combo, FALSE);
        gtk_combo_box_set_active(GTK_COMBO_BOX(img->aspect_ratio_combo), -1);
    }
    else
    {
        gtk_widget_set_sensitive(img->aspect_ratio_combo, TRUE);
        store = GTK_LIST_STORE(gtk_combo_box_get_model(GTK_COMBO_BOX(img->aspect_ratio_combo)));
        gtk_list_store_clear(store);
        i = 0;
        while (video_format_list[video_format].aspect_ratio_list[i].name != NULL) {
            gtk_list_store_append( store, &iter );
            gtk_list_store_set( store, &iter, 0,
                          video_format_list[video_format].aspect_ratio_list[i].name, -1 );
            i++;
        }
        gtk_combo_box_set_active(GTK_COMBO_BOX(img->aspect_ratio_combo), 0);
    }

    /* FPS */
    store = GTK_LIST_STORE(gtk_combo_box_get_model(GTK_COMBO_BOX(img->fps_combo)));
    gtk_list_store_clear(store);
    i = 0;
    while (video_format_list[video_format].fps_list[i].name != NULL) {
        gtk_list_store_append( store, &iter );
        gtk_list_store_set( store, &iter, 0, video_format_list[video_format].fps_list[i].name, -1 );
        i++;
    }
    gtk_combo_box_set_active(GTK_COMBO_BOX(img->fps_combo),0);


    /* Bitrate */
    if (video_format_list[video_format].bitratelist == NULL)
    {
        gtk_widget_set_sensitive(img->bitrate_combo, FALSE);
        gtk_combo_box_set_active(GTK_COMBO_BOX(img->bitrate_combo),-1);
    }
    else
    {
        gtk_widget_set_sensitive(img->bitrate_combo, TRUE);
        store = GTK_LIST_STORE(gtk_combo_box_get_model(GTK_COMBO_BOX(img->bitrate_combo)));
        gtk_list_store_clear(store);
        i = 0;
        while (video_format_list[video_format].bitratelist[i].name != NULL) {
            gtk_list_store_append( store, &iter );
            gtk_list_store_set( store, &iter, 0, gettext(video_format_list[video_format].bitratelist[i].name), -1 );
            i++;
        }
        gtk_combo_box_set_active(GTK_COMBO_BOX(img->bitrate_combo),0);
    }

    /* This triggers img_video_size_changed and presets other combo boxes to default parameters */
    gtk_combo_box_set_active(GTK_COMBO_BOX(img->video_size_combo), 0);
}

static void img_video_size_changed (GtkComboBox * UNUSED(combo), img_window_struct *img)
{
    gint size_idx, format_idx, index;

    size_idx = gtk_combo_box_get_active(GTK_COMBO_BOX(img->video_size_combo));
    if (size_idx == -1)
        return;
    format_idx = gtk_combo_box_get_active(GTK_COMBO_BOX(img->video_format_combo));

    index = video_format_list[format_idx].sizelist[size_idx].default_fps_idx;
    if (index != -1)
        gtk_combo_box_set_active(GTK_COMBO_BOX(img->fps_combo), index);

    index = video_format_list[format_idx].sizelist[size_idx].default_aspect_ratio_idx;
    if (index != -1)
        gtk_combo_box_set_active(GTK_COMBO_BOX(img->aspect_ratio_combo), index);

    index = video_format_list[format_idx].sizelist[size_idx].default_bitrate_idx;
    if (index != -1)
        gtk_combo_box_set_active(GTK_COMBO_BOX(img->bitrate_combo), index);
}

void img_get_format_options(img_window_struct *img)
{
    gint    video_format_index, video_size_index;

    video_format_index = gtk_combo_box_get_active(GTK_COMBO_BOX(img->video_format_combo));
    video_size_index = gtk_combo_box_get_active(GTK_COMBO_BOX(img->video_size_combo));

    img->video_format_index = video_format_index;
    img->video_size[0] = video_format_list[video_format_index].sizelist[video_size_index].x;
    img->video_size[1] = video_format_list[video_format_index].sizelist[video_size_index].y;
    img->aspect_ratio_index = gtk_combo_box_get_active(GTK_COMBO_BOX(img->aspect_ratio_combo));
    img->bitrate_index = gtk_combo_box_get_active(GTK_COMBO_BOX(img->bitrate_combo));
    img->fps_index = gtk_combo_box_get_active(GTK_COMBO_BOX(img->fps_combo));
    img->export_fps = video_format_list[video_format_index].fps_list[img->fps_index].numerator;
    img->export_fps /= video_format_list[video_format_index].fps_list[img->fps_index].denominator;
    img_image_area_update_size(img);
    img->bye_bye_transition = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(img->bye_bye_transition_checkbox));
}

void img_set_format_options(img_window_struct *img)
{
    gint i;
    struct video_size *size_list;

    /* Video format */
    gtk_combo_box_set_active(GTK_COMBO_BOX(img->video_format_combo), img->video_format_index);

	/* Bye bye transition */
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(img->bye_bye_transition_checkbox), img->bye_bye_transition);

    /* size list */
    size_list = video_format_list[img->video_format_index].sizelist;
    i = 0;
    while (size_list[i].name != NULL)
    {
        if (img->video_size[0] == size_list[i].x
            && img->video_size[1] == size_list[i].y)
        {
            gtk_combo_box_set_active(GTK_COMBO_BOX(img->video_size_combo), i);
            break;
        }
        i++;
    }
    if (size_list[i].name == NULL) {
        img_message(img, FALSE, "No video size found\n"); /* FIXME - add a custom Size option */
    }

    /* Aspect Ratio */
    if (video_format_list[img->video_format_index].aspect_ratio_list != NULL)
        gtk_combo_box_set_active(GTK_COMBO_BOX(img->aspect_ratio_combo), img->aspect_ratio_index);

    /* Bitrate */
    if (video_format_list[img->video_format_index].bitratelist != NULL)
        gtk_combo_box_set_active(GTK_COMBO_BOX(img->bitrate_combo), img->bitrate_index);
    
    /* FPS */
    gtk_combo_box_set_active(GTK_COMBO_BOX(img->fps_combo), img->fps_index);
}

