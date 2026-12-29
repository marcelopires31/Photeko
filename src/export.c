/*
** Copyright (c) 2009-2019 Giuseppe Torelli <colossus73@gmail.com>
** Copyright (C) 2009 Tadej Borovšak   <tadeboro@gmail.com>
**
** This program is free software; you can redistribute it and/or modify
** it under the terms of the GNU General Public License as published by
** the Free Software Foundation; either version 2 of the License, or
** (at your option) any later version.
** 
** This program is distributed in the hope that it will be useful,
** but WITHOUT ANY WARRANTY; without even the implied warranty of
** MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
** GNU General Public License for more details.
** 
** You should have received a copy of the GNU General Public License
** along with this program; if not, write to the Free Software 
** Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.
*/

#include "export.h"
#include "logos.h"
#include "musicmix.h"
#include "support.h"
#include "callbacks.h"
#include "audio.h"
#include "img_sox.h"
#include <fcntl.h>
#include <glib/gstdio.h>
#include "video_formats.h"
#include "template.h"
#include "festive.h"
#include "video.h"
#include "brand.h"
#include "timeline.h"
#include <sys/wait.h>
#include <signal.h>

/* TRUE while a finished export closes: the encoder may end on its own */
static gboolean export_finished = FALSE;

/* Only the marked zone (I/O) of the timeline */
static gboolean   zone_on = FALSE, zone_done = FALSE;
static gdouble    zone_a = 0, zone_b = 0;
static GtkWidget *zone_check = NULL;

/* Animated GIF instead of a video */
static gboolean   gif_mode = FALSE;
static GtkWidget *gif_w_combo = NULL, *gif_fps_combo = NULL;
static const gint gif_widths[] = { 320, 480, 640, 800 };
static const gint gif_rates[]  = { 10, 12, 15, 20 };

static gboolean img_zone_finish( img_window_struct *img );

/* Is the frame being rendered part of the file? Outside the zone it is not;
 * past its end the export is over. */
static gboolean
export_frame_wanted( img_window_struct *img )
{
	gdouble t;

	if( ! zone_on )
		return( TRUE );
	t = img->displayed_frame / (gdouble)img->export_fps;
	if( t + 1e-6 < zone_a )
		return( FALSE );
	if( t + 1e-6 >= zone_b )
	{
		if( ! zone_done )
		{
			zone_done = TRUE;
			g_idle_add( (GSourceFunc)img_zone_finish, img );
		}
		return( FALSE );
	}
	return( TRUE );
}

/* Slide shown before the one being exported (for template cross-fades) */
static slide_struct *export_prev_slide = NULL;

static GtkWidget *
img_create_export_dialog( img_window_struct  *img,
						  const gchar        *title,
						  GtkWindow          *parent,
						  GtkEntry          **entry,
						  GtkWidget         **box );

/* Look of the export windows */
static const gchar *export_css =
	".export-title { font-size: 22px; font-weight: 800; }"
	".export-sub { opacity: 0.70; }"
	".export-field { font-weight: 700; font-size: 12px; opacity: 0.75; }"
	".export-card { background: alpha(currentColor, 0.06); border-radius: 14px; padding: 14px; }"
	".export-chip { background: alpha(currentColor, 0.10); border-radius: 12px; padding: 2px 10px; font-size: 12px; }"
	".export-percent { font-size: 34px; font-weight: 800; }"
	"progressbar.export-big trough { min-height: 14px; border-radius: 8px; }"
	"progressbar.export-big progress { min-height: 14px; border-radius: 8px;"
	"   background-image: linear-gradient(to right, #27c4f5, #2f6fed); }"
	"progressbar.export-thin trough { min-height: 6px; border-radius: 4px; }"
	"progressbar.export-thin progress { min-height: 6px; border-radius: 4px; background-image: none; background-color: alpha(currentColor, 0.45); }"
	".export-btn { border-radius: 20px; padding: 6px 20px; }";

static void
img_export_css_init( void )
{
	static gboolean done = FALSE;
	GtkCssProvider *prov;

	if( done )
		return;
	done = TRUE;
	prov = gtk_css_provider_new();
	gtk_css_provider_load_from_data( prov, export_css, -1 );
	gtk_style_context_add_provider_for_display( gdk_display_get_default(), GTK_STYLE_PROVIDER( prov ),
												GTK_STYLE_PROVIDER_PRIORITY_APPLICATION );
	g_object_unref( prov );
}

static void
img_export_entry_changed( GtkEditable *editable, GtkWidget *dialog )
{
	const gchar *t = gtk_editable_get_text( editable );
	gtk_dialog_set_response_sensitive( GTK_DIALOG( dialog ), GTK_RESPONSE_ACCEPT, t && *t );
}

static void
img_export_entry_activate( GtkWidget *dialog )
{
	if( gtk_widget_get_sensitive( gtk_dialog_get_widget_for_response( GTK_DIALOG( dialog ), GTK_RESPONSE_ACCEPT ) ) )
		gtk_dialog_response( GTK_DIALOG( dialog ), GTK_RESPONSE_ACCEPT );
}

/* Folder of the video being exported, to offer "Show in folder" at the end */
static gchar *export_out_path = NULL;

static gboolean
img_prepare_audio( img_window_struct *img );

static gboolean
img_start_export( img_window_struct *img );

static gboolean
img_run_encoder( img_window_struct *img );

static gboolean
img_export_transition( img_window_struct *img );

static gboolean
img_export_transition( img_window_struct *img );

static gboolean
img_export_still( img_window_struct *img );

static void
img_export_pause_unpause( GtkToggleButton   *button,
						  img_window_struct *img );

static gboolean
img_export_frame_to_ppm( cairo_surface_t *surface,
						 gint             file_desc );

#define img_fail_export(img, msg, ...) { \
    gchar *string; \
    string = g_strdup_printf( _("Failed while exporting slide %d :" msg), img->export_slide + 1, __VA_ARGS__); \
    img_message(img, TRUE, string); \
    gtk_label_set_label( GTK_LABEL( img->export_label ), string ); \
    g_free( string ); \
    img_stop_export(img); \
}

/*
 * img_create_export_dialog:
 * @title: title to display with dialog
 * @parent: parent window of this dialog
 * @box: a pointer to set to GtkVBox, or NULL
 *
 * This is convenience function used to create base for every export dialog. It
 * returns GtkDialog that should be displayed using gtk_dialog_run.
 *
 * If parameter passed in is not NULL, it will be filled with GtkVBox that can
 * be used to add optional content (this is just a convience, since accessing
 * content area of dialog box is somewhat complicated and depends on the GTK+
 * version being used).
 *
 * Aditionally, it also performs checking to avoid export being called more that
 * once at any time or along side preview.
 *
 * Return value: newly created GtkDialog or NULL if export is already running.
 */
static GtkWidget *
img_create_export_dialog( img_window_struct  *img,
						  const gchar        *title,
						  GtkWindow          *parent,
						  GtkEntry          **entry,
						  GtkWidget         **box )
{
	GtkWidget    *dialog;
	GtkWidget    *vbox, *vbox1;
	GtkWidget    *vbox_frame1;
	GtkWidget    *label, *label1;
	GtkWidget    *slideshow_title_entry;
	GtkTreeModel *model;
	GtkTreeIter   iter;

	/* Abort if preview is running */
	if( img->preview_is_running )
		return( NULL );

	/* Abort if export is running */
	if( img->export_is_running )
		return( NULL );

	/* Switch mode */
	if( img->mode == 1 )
	{
		img->auto_switch = TRUE;
		img_switch_mode( img, 0 );
	}

	/* Abort if no slide is present */
	model = GTK_TREE_MODEL( img->thumbnail_model );
	if( ! gtk_tree_model_get_iter_first( model, &iter ) )
	{
		return( NULL );
	}

	/* Create dialog */
	img_export_css_init();
	dialog = gtk_dialog_new_with_buttons( _("Export video"), parent,
										  GTK_DIALOG_DESTROY_WITH_PARENT,
										  _("_Cancel"), GTK_RESPONSE_CANCEL,
										  _("_Export"), GTK_RESPONSE_ACCEPT,
										  NULL );
	gtk_widget_add_css_class( dialog, "export-dlg" );
	gtk_window_set_default_size( GTK_WINDOW( dialog ), 580, -1 );
	{
		GtkWidget *ok = gtk_dialog_get_widget_for_response( GTK_DIALOG( dialog ), GTK_RESPONSE_ACCEPT );
		if( ok )
			gtk_widget_add_css_class( ok, "suggested-action" );
	}

	vbox = gtk_dialog_get_content_area( GTK_DIALOG( dialog ) );
	vbox1 = gtk_box_new( GTK_ORIENTATION_VERTICAL, 12 );
	gtk_widget_set_margin_top( vbox1, 20 );
	gtk_widget_set_margin_bottom( vbox1, 10 );
	gtk_widget_set_margin_start( vbox1, 24 );
	gtk_widget_set_margin_end( vbox1, 24 );
	gtk_box_pack_start( GTK_BOX( vbox ), vbox1, TRUE, TRUE, 0 );

	/* Heading and a one line summary of what will be produced */
	label1 = gtk_label_new( gif_mode ? _("Export an animated GIF") : _("Export your video") );
	gtk_widget_add_css_class( label1, "export-title" );
	gtk_label_set_xalign( GTK_LABEL( label1 ), 0 );
	gtk_box_pack_start( GTK_BOX( vbox1 ), label1, FALSE, FALSE, 0 );
	{
		gchar *dur = img_convert_seconds_to_time( (gint)img->total_secs );
		gchar *sum = gif_mode ?
			g_strdup_printf( _("GIF made from the project (%d × %d)  ·  no sound  ·  %s"),
							 img->video_size[0], img->video_size[1], dur ) :
			g_strdup_printf( "%s  \xc2\xb7  %d \xc3\x97 %d  \xc2\xb7  %s fps  \xc2\xb7  %s",
			gettext( video_format_list[img->video_format_index].name ),
			img->video_size[0], img->video_size[1],
			video_format_list[img->video_format_index].fps_list[img->fps_index].name, dur );
		label = gtk_label_new( sum );
		gtk_widget_add_css_class( label, "export-sub" );
		gtk_label_set_xalign( GTK_LABEL( label ), 0 );
		gtk_label_set_wrap( GTK_LABEL( label ), TRUE );
		gtk_box_pack_start( GTK_BOX( vbox1 ), label, FALSE, FALSE, 0 );
		g_free( dur );
		g_free( sum );
	}

	/* Card with the file name */
	vbox_frame1 = gtk_box_new( GTK_ORIENTATION_VERTICAL, 8 );
	gtk_widget_add_css_class( vbox_frame1, "export-card" );
	gtk_box_pack_start( GTK_BOX( vbox1 ), vbox_frame1, TRUE, TRUE, 0 );

	label = gtk_label_new( _("Save as") );
	gtk_widget_add_css_class( label, "export-field" );
	gtk_label_set_xalign( GTK_LABEL( label ), 0 );
	gtk_box_pack_start( GTK_BOX( vbox_frame1 ), label, FALSE, FALSE, 0 );

	slideshow_title_entry = gtk_entry_new();
	gtk_entry_set_icon_from_icon_name( GTK_ENTRY( slideshow_title_entry ), GTK_ENTRY_ICON_SECONDARY, "folder-open-symbolic" );
	gtk_widget_set_tooltip_text( slideshow_title_entry, _("File name, with its folder") );
	g_signal_connect( slideshow_title_entry, "icon-press", G_CALLBACK( img_show_file_chooser ), img );
	gtk_widget_set_hexpand( slideshow_title_entry, TRUE );
	gtk_box_pack_start( GTK_BOX( vbox_frame1 ), slideshow_title_entry, FALSE, FALSE, 0 );

	/* Suggest a file name: project name (or "photeko-video") in the videos folder */
	{
		const gchar *videos = g_get_user_special_dir( G_USER_DIRECTORY_VIDEOS );
		const gchar *ext = gif_mode ? "gif" : ( ( video_format_list[img->video_format_index].file_extensions &&
							 video_format_list[img->video_format_index].file_extensions[0] ) ?
							 video_format_list[img->video_format_index].file_extensions[0] : "mp4" );
		gchar *base = NULL, *dir, *path;

		if( img->project_filename )
		{
			gchar *b = g_path_get_basename( img->project_filename );
			gchar *dot = strrchr( b, '.' );
			if( dot ) *dot = '\0';
			base = b;
		}
		else
			base = g_strdup( "photeko-video" );
		dir = g_strdup( ( img->project_current_dir && *img->project_current_dir ) ?
						img->project_current_dir : ( videos ? videos : g_get_home_dir() ) );
		path = g_strdup_printf( "%s%s%s.%s", dir, G_DIR_SEPARATOR_S, base, ext[0] == '.' ? ext + 1 : ext );
		gtk_editable_set_text( GTK_EDITABLE( slideshow_title_entry ), path );
		gtk_editable_set_position( GTK_EDITABLE( slideshow_title_entry ), -1 );
		g_free( path ); g_free( dir ); g_free( base );
	}

	label = gtk_label_new( _("Use the folder button to choose where to save the video.") );
	gtk_widget_add_css_class( label, "export-sub" );
	gtk_label_set_xalign( GTK_LABEL( label ), 0 );
	gtk_box_pack_start( GTK_BOX( vbox_frame1 ), label, FALSE, FALSE, 0 );

	/* GIF: width and frames per second */
	gif_w_combo = gif_fps_combo = NULL;
	if( gif_mode )
	{
		GtkWidget *row = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 8 );
		GtkWidget *l;
		gint k;

		gtk_widget_set_margin_top( row, 4 );
		l = gtk_label_new( _("Width:") );
		gtk_box_pack_start( GTK_BOX( row ), l, FALSE, FALSE, 0 );
		gif_w_combo = _gtk_combo_box_new_text( FALSE );
		for( k = 0; k < (gint)G_N_ELEMENTS( gif_widths ); k++ )
		{
			gchar *t = g_strdup_printf( _("%d pixels"), gif_widths[k] );
			GtkTreeIter ti;
			GtkListStore *ls = GTK_LIST_STORE( gtk_combo_box_get_model( GTK_COMBO_BOX( gif_w_combo ) ) );
			gtk_list_store_append( ls, &ti );
			gtk_list_store_set( ls, &ti, 0, t, -1 );
			g_free( t );
		}
		gtk_combo_box_set_active( GTK_COMBO_BOX( gif_w_combo ), 1 );
		gtk_box_pack_start( GTK_BOX( row ), gif_w_combo, FALSE, FALSE, 0 );
		l = gtk_label_new( _("Frames per second:") );
		gtk_widget_set_margin_start( l, 10 );
		gtk_box_pack_start( GTK_BOX( row ), l, FALSE, FALSE, 0 );
		gif_fps_combo = _gtk_combo_box_new_text( FALSE );
		for( k = 0; k < (gint)G_N_ELEMENTS( gif_rates ); k++ )
		{
			gchar *t = g_strdup_printf( "%d", gif_rates[k] );
			GtkTreeIter ti;
			GtkListStore *ls = GTK_LIST_STORE( gtk_combo_box_get_model( GTK_COMBO_BOX( gif_fps_combo ) ) );
			gtk_list_store_append( ls, &ti );
			gtk_list_store_set( ls, &ti, 0, t, -1 );
			g_free( t );
		}
		gtk_combo_box_set_active( GTK_COMBO_BOX( gif_fps_combo ), 1 );
		gtk_box_pack_start( GTK_BOX( row ), gif_fps_combo, FALSE, FALSE, 0 );
		gtk_box_pack_start( GTK_BOX( vbox_frame1 ), row, FALSE, FALSE, 0 );

		l = gtk_label_new( _("GIFs get big quickly: a few seconds work best (mark them with I and O on the timeline).") );
		gtk_widget_add_css_class( l, "export-sub" );
		gtk_label_set_xalign( GTK_LABEL( l ), 0 );
		gtk_label_set_wrap( GTK_LABEL( l ), TRUE );
		gtk_box_pack_start( GTK_BOX( vbox_frame1 ), l, FALSE, FALSE, 0 );
	}

	/* Only the marked zone */
	zone_check = NULL;
	{
		gdouble a, b;

		if( img_timeline_zone( &a, &b ) && b > a + 0.2 && a < img->total_secs )
		{
			gchar *ta = g_strdup_printf( "%d:%04.1f", (gint)( a / 60 ), fmod( a, 60 ) );
			gchar *tb = g_strdup_printf( "%d:%04.1f", (gint)( MIN( b, img->total_secs ) / 60 ), fmod( MIN( b, img->total_secs ), 60 ) );
			gchar *t = g_strdup_printf( _("Only the marked zone (I/O): %s to %s"), ta, tb );

			zone_check = gtk_check_button_new_with_label( t );
			gtk_widget_set_tooltip_text( zone_check, _("Exports just this stretch of the timeline, with its sound") );
			gtk_check_button_set_active( GTK_CHECK_BUTTON( zone_check ), gif_mode );
			gtk_box_pack_start( GTK_BOX( vbox_frame1 ), zone_check, FALSE, FALSE, 0 );
			g_object_set_data_full( G_OBJECT( zone_check ), "a", g_memdup2( &a, sizeof a ), g_free );
			g_object_set_data_full( G_OBJECT( zone_check ), "b", g_memdup2( &b, sizeof b ), g_free );
			g_free( ta ); g_free( tb ); g_free( t );
		}
	}

	/* What will be applied, as small chips */
	{
		GtkWidget    *chips = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 6 );
		GtkTreeModel *mm = gtk_tree_view_get_model( GTK_TREE_VIEW( img->music_file_treeview ) );
		GtkTreeIter   mi;
		gboolean      music = mm && gtk_tree_model_get_iter_first( mm, &mi );
		const gchar  *names[3];
		gint          n = 0, k;

		names[n++] = gif_mode ? _("No sound") : music ? _("With music") : _("No music");
		if( music && img->normalize_audio )
			names[n++] = _("Loudness normalized");
		if( img->blur_background )
			names[n++] = _("Blurred background");
		for( k = 0; k < n; k++ )
		{
			GtkWidget *chip = gtk_label_new( names[k] );
			gtk_widget_add_css_class( chip, "export-chip" );
			gtk_box_pack_start( GTK_BOX( chips ), chip, FALSE, FALSE, 0 );
		}
		gtk_box_pack_start( GTK_BOX( vbox1 ), chips, FALSE, FALSE, 0 );
	}

	/* The Export button needs a file name */
	g_signal_connect( slideshow_title_entry, "changed", G_CALLBACK( img_export_entry_changed ), dialog );
	g_signal_connect_swapped( slideshow_title_entry, "activate", G_CALLBACK( img_export_entry_activate ), dialog );
	img_export_entry_changed( GTK_EDITABLE( slideshow_title_entry ), dialog );

	if( box )
		*box = vbox_frame1;

	*entry = GTK_ENTRY( slideshow_title_entry );

	return( dialog );
}

/*
 * img_prepare_audio:
 * @img: global img_window_struct structure
 */
static gboolean
img_prepare_audio( img_window_struct *img )
{
	GtkTreeModel *model;
	GtkTreeIter   iter;
	gchar       **tmp;
	gchar        *inputs[100]; /* 100 audio files is current limit */
	gint          i = 0;
	guint          channels;
	gdouble       rate;
	gchar        *clips_wav = NULL, *duck = NULL;


	/* Set the export info */
	img->export_is_running = 2;

	model = gtk_tree_view_get_model( GTK_TREE_VIEW( img->music_file_treeview ) );
	if( gtk_tree_model_get_iter_first( model, &iter ) )
	{
		gchar *path, *filename;

		do
		{
			gtk_tree_model_get( model, &iter, 0, &path, 1, &filename, -1 );
			inputs[i] = g_strdup_printf( "%s%s%s", path,
										 G_DIR_SEPARATOR_S, filename );
			i++;
			g_free( path );
			g_free( filename );
		}
		while( gtk_tree_model_iter_next( model, &iter ) );
	}

	/* Clips that play backwards need their reversed copy before anything else */
	img_video_rev_prepare_all( img );

	/* Sound of the video clips, as one wav placed on the timeline */
	clips_wav = img_video_build_audio( img, &duck );

	/* Only the clips make sound */
	if( i == 0 && clips_wav )
	{
		gchar *p;

		tmp = g_strsplit( img->export_cmd_line, "<#AUDIO#>", 0 );
		g_free( img->export_cmd_line );
		img->export_cmd_line = g_strdup_printf( "%s-i \"%s\"%s", tmp[0], clips_wav, tmp[1] );
		g_strfreev( tmp );
		(void)p;
		g_free( clips_wav );
		g_free( duck );
		g_idle_add( (GSourceFunc)img_start_export, img );
		return( FALSE );
	}

	/* If no audio is present, simply update ffmpeg command line with -an */
	if( i == 0 )
	{
		/* Replace audio place holder */
		tmp = g_strsplit( img->export_cmd_line, "<#AUDIO#>", 0 );
		g_free( img->export_cmd_line );
		img->export_cmd_line = g_strjoin( NULL, tmp[0], "-an", tmp[1], NULL );
		/* No audio stream: the loudness filter has nothing to work on */
		{
			gchar *p = g_strrstr( img->export_cmd_line, "-af loudnorm=" );
			if( p )
				memset( p, ' ', strlen( "-af loudnorm=I=-16:TP=-1.5:LRA=11" ) );
		}

		/* Chain last export step - video export */
		g_idle_add( (GSourceFunc)img_start_export, img );

		return( FALSE );
	}

	/* Tracks moved on the timeline or with fades: mix them first */
	if( img_music_is_custom( img ) )
	{
		gchar *mix = img_music_build_mix( img, img->total_secs );

		if( mix )
		{
			tmp = g_strsplit( img->export_cmd_line, "<#AUDIO#>", 0 );
			g_free( img->export_cmd_line );
			if( clips_wav )
			{
				gchar *p = g_strrstr( tmp[0], "-af loudnorm=" ), *head;

				if( p )
					memset( p, ' ', strlen( "-af loudnorm=I=-16:TP=-1.5:LRA=11" ) );
				head = g_strdup( tmp[0] );
				p = g_strrstr( tmp[1], "-af loudnorm=" );
				if( p )
					memset( p, ' ', strlen( "-af loudnorm=I=-16:TP=-1.5:LRA=11" ) );
				img->export_cmd_line = g_strdup_printf(
					"%s-i \"%s\" -i \"%s\" -filter_complex "
					"\"[1:a]%s[m];[m][2:a]amix=inputs=2:duration=longest:normalize=0,alimiter=limit=0.95%s[aout]\" "
					"-map 0:v -map \"[aout]\"%s",
					head, mix, clips_wav,
					( duck && *duck ) ? duck : "anull",
					img->normalize_audio ? ",loudnorm=I=-16:TP=-1.5:LRA=11" : "",
					tmp[1] );
				g_free( head );
			}
			else
				img->export_cmd_line = g_strdup_printf( "%s-i \"%s\"%s", tmp[0], mix, tmp[1] );
			g_strfreev( tmp );
			g_free( mix );
			g_free( clips_wav );
			g_free( duck );
			g_idle_add( (GSourceFunc)img_start_export, img );
			return( FALSE );
		}
	}

	img_analyze_input_files( inputs, i, &rate, &channels );
	if( img_eliminate_bad_files( inputs, i, rate, channels, img ) )
	{
		/* Thread data structure */
		ImgThreadData *tdata = g_slice_new( ImgThreadData );

		/* FIFO path */
		img->fifo = g_build_filename( g_get_tmp_dir(), "img_audio_fifo", NULL );

		/* Replace audio place holder */
		tmp = g_strsplit( img->export_cmd_line, "<#AUDIO#>", 0 );
		g_free( img->export_cmd_line );

		if( clips_wav )
		{
			/* Music + clip sound: lower the music while a clip plays, mix, normalize */
			gchar *p = g_strrstr( tmp[0], "-af loudnorm=" );
			gchar *head;

			if( p )
				memset( p, ' ', strlen( "-af loudnorm=I=-16:TP=-1.5:LRA=11" ) );
			head = g_strdup( tmp[0] );
			p = g_strrstr( tmp[1], "-af loudnorm=" );
			if( p )
				memset( p, ' ', strlen( "-af loudnorm=I=-16:TP=-1.5:LRA=11" ) );
			img->export_cmd_line = g_strdup_printf(
				"%s-f flac -i %s -i \"%s\" -filter_complex "
				"\"[1:a]%s[m];[m][2:a]amix=inputs=2:duration=longest:normalize=0,alimiter=limit=0.95%s[aout]\" "
				"-map 0:v -map \"[aout]\"%s",
				head, img->fifo, clips_wav,
				( duck && *duck ) ? duck : "anull",
				img->normalize_audio ? ",loudnorm=I=-16:TP=-1.5:LRA=11" : "",
				tmp[1] );
			g_free( head );
		}
		else
			img->export_cmd_line = g_strdup_printf( "%s-f flac -i %s%s", tmp[0],
													img->fifo, tmp[1] );
		g_free( clips_wav );
		g_free( duck );

		/* Fill thread structure with data */
		tdata->sox_flags = &img->sox_flags;
		tdata->files     =  img->exported_audio;
		tdata->no_files  =  img->exported_audio_no;
		tdata->length    =  img->total_secs;
		tdata->fadeout   =  img->audio_fadeout;
		tdata->fifo      =  img->fifo;

		mkfifo( img->fifo, S_IRWXU );

		/* Spawn sox thread now. */
		g_atomic_int_set( &img->sox_flags, 0 );
		img->sox = g_thread_new( "Photeko" , (GThreadFunc)img_produce_audio_data,
									tdata);

		/* Chain last export step - video export */
		g_idle_add( (GSourceFunc)img_start_export, img );
	}
	else
	{
		/* User declined proposal */
		img_stop_export( img );
	}

	return( FALSE );
}

/*
 * img_start_export:
 * @img: global img_wndow_struct structure
 *
 * This function performs the last export step - spawns ffmpeg and initiates the
 * export progress indicators.
 *
 * Return value: Always returns FALSE, since we want it to be removed from main
 * context.
 */
static gboolean
img_start_export( img_window_struct *img )
{
	GtkTreeIter   iter;
	slide_struct *entry;
	GtkTreeModel *model;
	GtkWidget    *dialog;
	GtkWidget    *vbox, *hbox;
	GtkWidget    *label;
	GtkWidget    *progress;
	gchar        *string;
	cairo_t      *cr;

	/* Set export info */
	img->export_is_running = 3;

	/* Spawn ffmepg and abort if needed */
	if( ! img_run_encoder(img) )
	{
		img_stop_export(img);
		return( FALSE );
	}

	/* Create progress window with cancel and pause buttons, calculate
	 * the total number of frames to display. */
	img_export_css_init();
	dialog = gtk_window_new( GTK_WINDOW_TOPLEVEL );
	img->export_dialog = dialog;
	gtk_window_set_title( GTK_WINDOW( img->export_dialog ), _("Exporting your video") );
	g_signal_connect (G_OBJECT(img->export_dialog), "close-request", G_CALLBACK (on_close_export_dialog), img);
	gtk_widget_add_css_class( dialog, "export-dlg" );
	gtk_window_set_default_size( GTK_WINDOW( dialog ), 520, -1 );
	gtk_window_set_modal( GTK_WINDOW( dialog ), TRUE );
	gtk_window_set_transient_for( GTK_WINDOW( dialog ),
								  GTK_WINDOW( img->photeko_window ) );

	vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
	gtk_widget_set_margin_top( vbox, 22 );
	gtk_widget_set_margin_bottom( vbox, 20 );
	gtk_widget_set_margin_start( vbox, 26 );
	gtk_widget_set_margin_end( vbox, 26 );
	gtk_container_add( GTK_CONTAINER( dialog ), vbox );

	label = gtk_label_new( _("Exporting your video") );
	gtk_widget_add_css_class( label, "export-title" );
	gtk_label_set_xalign( GTK_LABEL( label ), 0 );
	gtk_box_pack_start( GTK_BOX( vbox ), label, FALSE, FALSE, 0 );

	/* Big percentage and the overall bar */
	img->export_percent_label = gtk_label_new( "0%" );
	gtk_widget_add_css_class( img->export_percent_label, "export-percent" );
	gtk_label_set_xalign( GTK_LABEL( img->export_percent_label ), 0 );
	gtk_box_pack_start( GTK_BOX( vbox ), img->export_percent_label, FALSE, FALSE, 0 );

	progress = gtk_progress_bar_new();
	gtk_widget_add_css_class( progress, "export-big" );
	img->export_pbar2 = progress;
	gtk_box_pack_start( GTK_BOX( vbox ), progress, FALSE, FALSE, 0 );

	/* Status line and the bar of the slide being rendered */
	label = gtk_label_new( _("Preparing for export ...") );
	gtk_widget_add_css_class( label, "export-sub" );
	gtk_label_set_xalign(GTK_LABEL(label), 0);
	gtk_accessible_update_property(GTK_ACCESSIBLE(label), GTK_ACCESSIBLE_PROPERTY_DESCRIPTION, _("Status of export"), -1);
	img->export_label = label;
	gtk_box_pack_start( GTK_BOX( vbox ), label, FALSE, FALSE, 4 );

	progress = gtk_progress_bar_new();
	gtk_widget_add_css_class( progress, "export-thin" );
	img->export_pbar1 = progress;
	gtk_box_pack_start( GTK_BOX( vbox ), progress, FALSE, FALSE, 0 );

	hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
	gtk_box_pack_start( GTK_BOX( vbox ), hbox, FALSE, FALSE, 4 );
	label = gtk_label_new( _("Elapsed time:") );
	gtk_widget_add_css_class( label, "export-sub" );
	gtk_box_pack_start( GTK_BOX( hbox ), label, FALSE, FALSE, 0 );
	img->elapsed_time_label = gtk_label_new(NULL);
	gtk_box_pack_start( GTK_BOX( hbox ), img->elapsed_time_label, FALSE, FALSE, 0 );

	hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
	gtk_widget_set_halign( hbox, GTK_ALIGN_END );
	gtk_widget_set_margin_top( hbox, 8 );
	gtk_box_pack_start( GTK_BOX( vbox ), hbox, FALSE, FALSE, 0 );
	img->export_actions_box = hbox;

	img->export_pause_button = gtk_toggle_button_new_with_label(_("Pause"));
	gtk_widget_add_css_class( img->export_pause_button, "export-btn" );
	g_signal_connect( G_OBJECT( img->export_pause_button ), "toggled",
					  G_CALLBACK( img_export_pause_unpause ), img );
	gtk_box_pack_start( GTK_BOX( hbox ), img->export_pause_button, FALSE, FALSE, 0 );

	img->export_cancel_button = gtk_button_new_with_label(_("Cancel"));
	gtk_widget_add_css_class( img->export_cancel_button, "export-btn" );
	g_signal_connect_swapped( G_OBJECT( img->export_cancel_button ), "clicked",
							  G_CALLBACK( img_close_export_dialog ), img );
	gtk_box_pack_start( GTK_BOX( hbox ), img->export_cancel_button, FALSE, FALSE, 0 );

	gtk_widget_show_all( dialog );

	/* Create first slide */
	img->image1 = cairo_image_surface_create( CAIRO_FORMAT_RGB24,
											  img->video_size[0],
											  img->video_size[1] );
	cr = cairo_create( img->image1 );
	cairo_set_source_rgb( cr, img->background_color[0],
							  img->background_color[1],
							  img->background_color[2] );
	cairo_paint( cr );
	cairo_destroy( cr );

	/* Load first image from model */
	model = GTK_TREE_MODEL( img->thumbnail_model );
	gtk_tree_model_get_iter_first( model, &iter );
	gtk_tree_model_get( model, &iter, 1, &entry, -1 );

	gboolean success = FALSE;

	if( ! entry->o_filename )
	{
		success = img_scale_gradient( entry->gradient, entry->g_start_point,
							entry->g_stop_point, entry->g_start_color,
							entry->g_stop_color, img->video_size[0],
							img->video_size[1], NULL, &img->image2 );
	}
	else
	{
		success = img_scale_image( entry->p_filename, img->video_ratio,
						 0, 0, img->distort_images,
						 img->background_color, NULL, &img->image2 );
	}

	if (!success) {
	    img->image2 = NULL;
	    img_stop_export(img);
	    return (FALSE);
	}

	/* Add export idle function and set initial values */
	img->export_is_running = 4;
	export_prev_slide = NULL;
	img->current_slide = entry;
	img->slide_t0 = 0;
	img->total_nr_frames = img->total_secs * img->export_fps;
	img->displayed_frame = 0;
	img->next_slide_off = 0;
	img_calc_next_slide_time_offset( img, img->export_fps );

	/* Create surfaces to be passed to transition renderer */
	img->image_from = cairo_image_surface_create( CAIRO_FORMAT_RGB24,
												  img->video_size[0],
												  img->video_size[1] );
	img->image_to = cairo_image_surface_create( CAIRO_FORMAT_RGB24,
												img->video_size[0],
												img->video_size[1] );
	img->exported_image = cairo_image_surface_create( CAIRO_FORMAT_RGB24,
													  img->video_size[0],
													  img->video_size[1] );

	if (entry->gradient == 3)
	{
		cairo_t	*cr;
		cr = cairo_create(img->image_from);
		cairo_set_source_rgb(cr,	entry->g_start_color[0],
									entry->g_start_color[1],
									entry->g_start_color[2] );
		cairo_paint( cr );
			
		cr = cairo_create(img->image_to);
		cairo_set_source_rgb(cr,	entry->g_stop_color[0],
									entry->g_stop_color[1],
									entry->g_stop_color[2] );
		cairo_paint( cr );
	}	

	/* Set stop points */
	img->cur_point = NULL;
	img->point1 = NULL;
	img->point2 = (ImgStopPoint *)( img->current_slide->no_points ?
									img->current_slide->points->data :
									NULL );

	/* Set first slide */
	gtk_tree_model_get_iter_first( GTK_TREE_MODEL( img->thumbnail_model ),
								   &img->cur_ss_iter );

	img->export_slide = 1;
	img->export_idle_func = (GSourceFunc)img_export_transition;
	img->source_id = g_idle_add( (GSourceFunc)img_export_transition, img );

	img->elapsed_timer = g_timer_new();

	string = g_strdup_printf( _("Slide %d export progress:"), 1 );
	/* I did this for the translators. ^^ */
	gtk_label_set_label( GTK_LABEL( img->export_label ), string );
	g_free( string );

	/* Update display */
	gtk_widget_queue_draw( img->image_area );

	return( FALSE );
}

gboolean
on_close_export_dialog(GtkWidget * UNUSED(widget), img_window_struct *img)
{
    img_close_export_dialog(img);
    return TRUE;
}

static void
img_export_show_folder( GtkButton *button, gpointer data )
{
	gchar *dir, *uri;
	(void)button; (void)data;
	if( ! export_out_path )
		return;
	dir = g_path_get_dirname( export_out_path );
	uri = g_filename_to_uri( dir, NULL, NULL );
	if( uri )
		g_app_info_launch_default_for_uri( uri, NULL, NULL );
	g_free( uri );
	g_free( dir );
}

/* If the export wasn't aborted by user display the close button
 * and wait for the user to click it to close the dialog. This
 * way the elapsed time is still shown until the dialog is closed */
void img_post_export(img_window_struct *img)
{
	gchar *dummy;

	/* Free all the allocated resources (the encoder finishes its frames) */
	export_finished = TRUE;
	img_stop_export(img);
	
	gtk_widget_hide(img->export_pause_button);
	gtk_progress_bar_set_fraction( GTK_PROGRESS_BAR( img->export_pbar1 ), 1);
	gtk_progress_bar_set_fraction( GTK_PROGRESS_BAR( img->export_pbar2 ), 1);
	gtk_label_set_text( GTK_LABEL( img->export_percent_label ), "100%" );
	gtk_label_set_text( GTK_LABEL( img->export_label ), _("Done! Your video is ready.") );
	gtk_button_set_label(GTK_BUTTON(img->export_cancel_button), _("Close"));
	if( export_out_path )
	{
		GtkWidget *open = gtk_button_new_with_label( _("Show in folder") );
		gtk_widget_add_css_class( open, "export-btn" );
		gtk_widget_add_css_class( open, "suggested-action" );
		g_signal_connect( open, "clicked", G_CALLBACK( img_export_show_folder ), NULL );
		gtk_box_pack_start( GTK_BOX( img->export_actions_box ), open, FALSE, FALSE, 0 );
		gtk_box_reorder_child_after( GTK_BOX( img->export_actions_box ), open, img->export_cancel_button );
	}
	g_signal_connect_swapped (img->export_cancel_button, "clicked", G_CALLBACK (gtk_widget_destroy), img->export_dialog);
	
	dummy = img_convert_seconds_to_time( (gint) img->elapsed_time);
	img_message(img,TRUE, _("Elapsed time: %s\n\n"), dummy);
	g_free(dummy);
}

void img_close_export_dialog(img_window_struct *img)
{
	img_stop_export(img);
	gtk_widget_destroy(img->export_dialog);
}

/*
 * img_stop_export:
 * @img: global img_window_struct structure
 *
 * This function should be called whenever we want to terminate export. It'll
 * take care of removing any idle functions, terminating any spawned processes
 * or threads, etc.
 *
 * If this function needs to be connected to some kind of widget as a callback,
 * this should be done using g_signal_connect_swapped, since we're not
 * interested in widget that caused the termination.
 *
 * Return value: always FALSE, since this function can be also called as an idle
 * callback and needs to remove itelf from main context.
 */
gboolean
img_stop_export( img_window_struct *img )
{
	img_video_close();
	img_template_set_progress( -1 );

	/* Do any additional tasks */
	if( img->export_is_running > 3 )
	{
		gint64 until;

		g_source_remove( img->source_id );
		if( export_finished )
		{
			/* Normal end: closing the pipe tells ffmpeg the video is over, and
			 * it still has to encode the frames it holds (x264 looks ahead
			 * dozens of frames). Interrupting it here cut the end of videos. */
			close( img->file_desc );
			until = g_get_monotonic_time() + 600 * G_USEC_PER_SEC;
		}
		else
		{
			kill( img->encoder_pid, SIGINT );
			close( img->file_desc );
			until = g_get_monotonic_time() + 10 * G_USEC_PER_SEC;
		}
		while( waitpid( img->encoder_pid, NULL, WNOHANG ) == 0 )
		{
			if( g_get_monotonic_time() > until )
			{
				kill( img->encoder_pid, SIGKILL );
				waitpid( img->encoder_pid, NULL, 0 );
				break;
			}
			while( g_main_context_iteration( NULL, FALSE ) )
				;
			g_usleep( 20000 );
		}
		export_finished = FALSE;
		g_spawn_close_pid( img->encoder_pid );

		/* Free ffmpeg cmd line */
		g_free( img->export_cmd_line );
	
		/* Destroy images that were used */
		if (img->image1) cairo_surface_destroy( img->image1 );
		if (img->image2) cairo_surface_destroy( img->image2 );
		cairo_surface_destroy( img->image_from );
		cairo_surface_destroy( img->image_to );
		cairo_surface_destroy( img->exported_image );

		/* Stops the timer */
		g_timer_destroy(img->elapsed_timer);
	}

	if( img->export_is_running > 1 )
	{
		/* Kill sox thread */
		if( img->exported_audio_no )
		{
			int i;

			if( g_atomic_int_get( &img->sox_flags ) != 2 )
			{
				gint   fd;
				guchar buf[1024];

				g_atomic_int_set( &img->sox_flags, 1 );

				/* Flush any buffered audio data from pipe */
				fd = open( img->fifo, O_RDONLY );
				while( read( fd, buf, sizeof( buf ) ) )
					;
				close( fd );
			}

			/* Wait for thread to finish */
			g_thread_join( img->sox );
			img->sox = NULL;

			for( i = 0; i < img->exported_audio_no; i++ )
				g_free( img->exported_audio[i] );
			img->exported_audio = NULL;
			img->exported_audio_no = 0;
		}
	}

	/* If we created FIFO, we need to destroy it now */
	if( img->fifo )
	{
		g_unlink( img->fifo );
		g_free( img->fifo );
		img->fifo = NULL;
	}

	/* Indicate that export is not running any more */
	img->export_is_running = 0;

	/* Switch mode if needed */
	if( img->auto_switch )
	{
		img->auto_switch = FALSE;
		img_switch_mode( img, 1 );
	}
	else
	{
		/* Redraw preview area */
		gtk_widget_queue_draw( img->image_area );
	}

	return( FALSE );
}

/* Moment of the video (s) of the frame being drawn */
static gdouble
img_frame_time( img_window_struct *img )
{
	gdouble rate = img->export_is_running ? img->export_fps : img->preview_fps;

	return( img->slide_t0 + img->slide_cur_frame / MAX( 1.0, rate ) );
}

/* ---- next picture loaded in the background ---------------------------------
 * While a slide plays, the picture of the next one is decoded and scaled in a
 * thread, so the change of slide does not stop the preview (a 12 MP JPEG can
 * take a good part of a second on a modest computer). */
typedef struct
{
	gchar           *file;
	gdouble          ratio, color[3];
	gint             height;
	gboolean         distort, ok;
	cairo_surface_t *surface;
} Prefetch;

static GThread  *pf_thread = NULL;
static Prefetch *pf = NULL;

static gpointer
pf_run( gpointer d )
{
	Prefetch *p = d;

	p->ok = img_scale_image( p->file, p->ratio, 0, p->height, p->distort, p->color, NULL, &p->surface );
	return( NULL );
}

static void
pf_drop( void )
{
	if( pf_thread )
		g_thread_join( pf_thread );
	pf_thread = NULL;
	if( pf )
	{
		if( pf->surface )
			cairo_surface_destroy( pf->surface );
		g_free( pf->file );
		g_free( pf );
	}
	pf = NULL;
}

/* Starts loading the picture of the slide after the current one */
void
img_prefetch_next_slide( img_window_struct *img )
{
	GtkTreeIter   it = img->cur_ss_iter;
	slide_struct *n = NULL;

	if( ! gtk_tree_model_iter_next( GTK_TREE_MODEL( img->thumbnail_model ), &it ) )
		return;
	gtk_tree_model_get( GTK_TREE_MODEL( img->thumbnail_model ), &it, 1, &n, -1 );
	if( ! n || ! n->o_filename || ! n->p_filename )
		return;
	if( pf && ! g_strcmp0( pf->file, n->p_filename ) && pf->height == img_frame_h( img ) )
		return;
	pf_drop();
	pf = g_new0( Prefetch, 1 );
	pf->file = g_strdup( n->p_filename );
	pf->ratio = img->video_ratio;
	pf->height = img_frame_h( img );
	pf->distort = img->distort_images;
	memcpy( pf->color, img->background_color, sizeof( pf->color ) );
	pf_thread = g_thread_new( "photeko-prefetch", pf_run, pf );
}

/* The picture loaded in the background, if it is @file at the right size */
static gboolean
pf_take( const gchar *file, gint height, cairo_surface_t **out )
{
	gboolean ok = FALSE;

	if( pf && ! g_strcmp0( pf->file, file ) && pf->height == height )
	{
		if( pf_thread )
			g_thread_join( pf_thread );
		pf_thread = NULL;
		if( pf->ok && pf->surface )
		{
			*out = pf->surface;
			pf->surface = NULL;
			ok = TRUE;
		}
	}
	pf_drop();
	return( ok );
}

/*
 * img_prepare_pixbufs:
 * @img: global img_window_struct
 * @preview: do we load image for preview
 *
 * This function is used when previewing or exporting slideshow. It goes
 * through the model and prepares everything for next transition.
 *
 *
 * This function also sets img->point[12] that are used for transitions.
 *
 * Return value: TRUE if images have been succefully prepared, FALSE otherwise.
 */
gboolean
img_prepare_pixbufs( img_window_struct *img)
{
	GtkTreeModel    *model;
	GtkTreePath     *path;
	gchar			*selected_slide_nr;
	static gboolean  last_transition = TRUE;
	gboolean success;

	model = GTK_TREE_MODEL( img->thumbnail_model );

	/* Get last stop point of current slide */
	img->point1 = (ImgStopPoint *)( img->current_slide->no_points ?
									g_list_last( img->current_slide->points )->data :
									NULL );

	/* save the cur iter in the iconview to unselect the slide before selecting the next one */
	img->prev_ss_iter = img->cur_ss_iter;

	if( last_transition && gtk_tree_model_iter_next( model, &img->cur_ss_iter ) )
	{
		img->cur_nr_of_selected_slide++;
		path = gtk_tree_model_get_path(GTK_TREE_MODEL(model), &img->prev_ss_iter); 
		if (path)
		{	
			gtk_icon_view_unselect_path (GTK_ICON_VIEW(img->thumbnail_iconview), path);
			gtk_tree_path_free(path);
		}
		path = gtk_tree_model_get_path(GTK_TREE_MODEL(model), &img->cur_ss_iter); 
		gtk_icon_view_select_path (GTK_ICON_VIEW(img->thumbnail_iconview), path);
		gtk_icon_view_scroll_to_path(GTK_ICON_VIEW(img->thumbnail_iconview), path, FALSE, 0.0, 0.0);
		gtk_tree_path_free(path);
		
		selected_slide_nr = g_strdup_printf("%d",img->cur_nr_of_selected_slide);
		gtk_entry_set_text(GTK_ENTRY(img->slide_number_entry),selected_slide_nr);
		g_free(selected_slide_nr);

		/* We have next iter, so prepare for next round */
		cairo_surface_destroy( img->image1 );
		img->image1 = img->image2;
		export_prev_slide = img->current_slide;
		gtk_tree_model_get( model, &img->cur_ss_iter, 1, &img->current_slide, -1 );
		img->slide_t0 = img_slide_start_time( img, img->current_slide );

		if( ! img->current_slide->o_filename )
		{
			img_scale_gradient( img->current_slide->gradient,
								img->current_slide->g_start_point,
								img->current_slide->g_stop_point,
								img->current_slide->g_start_color,
								img->current_slide->g_stop_color,
								img_frame_w(img),
								img_frame_h(img), NULL, &img->image2 );
		}
		else
		{
			success = pf_take( img->current_slide->p_filename, img_frame_h(img), &img->image2 ) ||
					  img_scale_image( img->current_slide->p_filename, img->video_ratio,
								0, img_frame_h(img), img->distort_images,
								img->background_color, NULL, &img->image2 );

			if (!success)
			{
				img->image2 = NULL;
				img_fail_export(img, "while loading file %s", img->current_slide->p_filename);
				return (FALSE);
			}
		}
		/* Get first stop point */
		img->point2 = (ImgStopPoint *)( img->current_slide->no_points ?
										img->current_slide->points->data :
										NULL );

		return( TRUE );
	}
	else if (last_transition)
	{
		if( img->bye_bye_transition )
		{
			cairo_t *cr;

			/* We displayed last image, but bye-bye transition hasn't
			 * been displayed. */
		
			last_transition = FALSE;
			cairo_surface_destroy( img->image1 );
			img->image1 = img->image2;

			img->image2 = cairo_image_surface_create( CAIRO_FORMAT_RGB24,
													  img_frame_w(img),
													  img_frame_h(img) );
			cr = cairo_create( img->image2 );
			cairo_set_source_rgb( cr, img->background_color[0],
									  img->background_color[1],
									  img->background_color[2] );
			cairo_paint( cr );
			cairo_destroy( cr );

			export_prev_slide = img->current_slide;
			img->slide_t0 = img_slide_start_time( img, export_prev_slide ) +
							( export_prev_slide->render ? export_prev_slide->speed : 0 ) + export_prev_slide->duration;
			img->current_slide = &img->final_transition;
			img->point2 = NULL;
			return( TRUE );
		}
		
	}
	/* Unselect the last selected item during the preview */
	GList *list;
	list = gtk_icon_view_get_selected_items(GTK_ICON_VIEW(img->thumbnail_iconview));

	if (list)
	{
		gtk_icon_view_unselect_path (GTK_ICON_VIEW(img->thumbnail_iconview), (GtkTreePath*)list->data);
		GList *node0;
		for(node0 = list;node0 != NULL;node0 = node0->next) {
			gtk_tree_path_free(node0->data);
		}
		g_list_free (list);
	}

	/*  Reselect the first selected slide before the preview if any */
	if (img->first_selected_path)
	{
		gtk_icon_view_select_path (GTK_ICON_VIEW(img->thumbnail_iconview), img->first_selected_path);
		gtk_icon_view_scroll_to_path(GTK_ICON_VIEW(img->thumbnail_iconview), img->first_selected_path, FALSE, 0.0, 0.0);
	}

	/* We're done now */
	last_transition = TRUE;
	return( FALSE );
}

/*
 * img_run_encoder:
 * @img:
 *
 * Tries to start encoder.
 *
 * Return value: TRUE if encoder has been started succesfully, else FALSE.
 */
static gboolean
img_run_encoder( img_window_struct *img )
{
	GtkWidget  *message;
	GError     *error = NULL;
	gchar     **argv;
	gint		argc;
	gboolean    ret;

	if( zone_on )
	{
		/* The sound starts where the zone starts */
		gchar   a[32], l[32], *ins;
		GString *g = g_string_new( img->export_cmd_line );
		const gchar *pats[] = { " -i \"", "-f flac -i " };
		gint k;

		g_ascii_formatd( a, sizeof a, "%.3f", zone_a );
		g_ascii_formatd( l, sizeof l, "%.3f", zone_b - zone_a );
		ins = g_strdup_printf( "-ss %s -t %s ", a, l );
		for( k = 0; k < 2; k++ )
		{
			gssize from = 0;
			gchar *hit;

			while( ( hit = strstr( g->str + from, pats[k] ) ) )
			{
				gssize pos = hit - g->str + ( k == 0 ? 1 : 0 );
				g_string_insert( g, pos, ins );
				from = pos + strlen( ins ) + strlen( pats[k] );
			}
		}
		g_free( ins );
		g_free( img->export_cmd_line );
		img->export_cmd_line = g_string_free( g, FALSE );
	}
	if( ! g_shell_parse_argv( img->export_cmd_line, &argc, &argv, &error ) )
	{
		message = gtk_message_dialog_new( GTK_WINDOW( img->photeko_window ),
										  GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
										  GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE,
										  _("Failed to launch the encoder!" ) );
		gtk_message_dialog_format_secondary_text( GTK_MESSAGE_DIALOG( message ),
												  "%s.", error->message );
		gtk_dialog_run( GTK_DIALOG( message ) );
		gtk_widget_destroy( message );
		g_error_free( error );
		return( FALSE );
	}
	img_message(img, FALSE, "Running %s\n", img->export_cmd_line);

	/* Not reaped automatically: at the end Photeko waits for the encoder to
	 * write its last frames (see img_stop_export) */
	ret = g_spawn_async_with_pipes( NULL, argv, NULL,
									G_SPAWN_SEARCH_PATH | G_SPAWN_DO_NOT_REAP_CHILD,
									NULL, NULL, &img->encoder_pid,
									&img->file_desc,
                                    NULL,               /* print to standard_output */
                                    NULL,               /* print to standard_error */
                                    &error );
	if( ! ret )
	{
		message = gtk_message_dialog_new( GTK_WINDOW( img->photeko_window ),
										  GTK_DIALOG_MODAL |
										  GTK_DIALOG_DESTROY_WITH_PARENT,
										  GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE,
										  _("Failed to launch the encoder!" ) );
		gtk_message_dialog_format_secondary_text( GTK_MESSAGE_DIALOG( message ),
												  "%s.", error->message );
		gtk_dialog_run( GTK_DIALOG( message ) );
		gtk_widget_destroy( message );
		g_error_free( error );
	}

	g_strfreev( argv );

	return( ret );
}

/*
 * img_calc_next_slide_time_offset:
 * @img: global img_window_struct structure
 * @rate: frame rate to be used for calculations
 *
 * This function will calculate:
 *   - time offset of next slide (img->next_slide_off)
 *   - number of frames for current slide (img->slide_nr_frames)
 *   - number of slides needed for transition (img->slide_trans_frames)
 *   - number of slides needed for still part (img->slide_still_franes)
 *   - reset current slide counter to 0 (img->slide_cur_frame)
 *   - number of frames for subtitle animation (img->no_text_frames)
 *   - reset current subtitle counter to 0 (img->cur_text_frame)
 *
 * Return value: new time offset. The same value is stored in
 * img->next_slide_off.
 */
gdouble
img_calc_next_slide_time_offset( img_window_struct *img,
								 gdouble            rate )
{
	if( img->current_slide->render )
	{
		img->next_slide_off += img->current_slide->duration +
							   img->current_slide->speed;
		img->slide_trans_frames = MAX( 2, (guint)( img->current_slide->speed * rate + 0.5 ) );
	}
	else
	{
		img->next_slide_off += img->current_slide->duration;
		img->slide_trans_frames = 0;
	}

	img->slide_nr_frames = img->next_slide_off * rate - img->displayed_frame;
	img->slide_cur_frame = 0;
	img->slide_still_frames = img->slide_nr_frames - img->slide_trans_frames;

	/* Calculate subtitle frames */
	if( img->current_slide->subtitle )
	{
		img->cur_text_frame = 0;
		img->no_text_frames = img->current_slide->anim_duration * rate;
	}

	return( img->next_slide_off );
}

/*
 * img_export_transition:
 * @img:
 *
 * This is idle callback function that creates transition frames. When
 * transition is complete, it detaches itself from main context and connects
 * still export function.
 *
 * Return value: TRUE if transition isn't exported completely, FALSE otherwise.
 */
static gboolean
img_export_transition( img_window_struct *img )
{
	gchar   string[10];
	gchar	*dummy;
	gdouble export_progress;

	/* If we rendered all transition frames, connect still export */
	if( img->slide_cur_frame == img->slide_trans_frames )
	{
		img->export_idle_func = (GSourceFunc)img_export_still;
		img->source_id = g_idle_add( (GSourceFunc)img_export_still, img );

		return( FALSE );
	}

	/* Draw one frame of transition animation */
	img_render_transition_frame( img );

	/* Increment global frame counters and update progress bars */
	img->slide_cur_frame++;
	img->displayed_frame++;

	export_progress = CLAMP( (gdouble)img->slide_cur_frame /
									  img->slide_nr_frames, 0, 1 );
	snprintf( string, 10, "%.2f%%", export_progress * 100 );
	gtk_progress_bar_set_fraction( GTK_PROGRESS_BAR( img->export_pbar1 ),
								   export_progress );
	gtk_progress_bar_set_text( GTK_PROGRESS_BAR( img->export_pbar1 ), string );
	export_progress = CLAMP( (gdouble)img->displayed_frame /
									  img->total_nr_frames, 0, 1 );
	snprintf( string, 10, "%.2f%%", export_progress * 100 );
	gtk_progress_bar_set_fraction( GTK_PROGRESS_BAR( img->export_pbar2 ),
								   export_progress );
	gtk_progress_bar_set_text( GTK_PROGRESS_BAR( img->export_pbar2 ), string );
	{ gchar *pc = g_strdup_printf( "%d%%", (gint)( export_progress * 100 ) );
	  gtk_label_set_text( GTK_LABEL( img->export_percent_label ), pc ); g_free( pc ); }

	/* Update the elapsed time */
	img->elapsed_time = g_timer_elapsed(img->elapsed_timer, NULL);  
	dummy = img_convert_seconds_to_time( (gint) img->elapsed_time);
	gtk_label_set_text(GTK_LABEL(img->elapsed_time_label), dummy);
	g_free(dummy);

	/* Draw every 10th frame of animation on screen 
	if( img->displayed_frame % 10 == 0 )
		gtk_widget_queue_draw( img->image_area );*/

	return( TRUE );
}

/*
 * img_export_still:
 * @img:
 *
 * Idle callback that outputs still image frames. When enough frames has been
 * outputed, it connects transition export.
 *
 * Return value: TRUE if more still frames need to be exported, else FALSE.
 */
static gboolean
img_export_still( img_window_struct *img )
{
	gdouble export_progress;
	gchar	*dummy;

	/* If there is next slide, connect transition preview, else finish
	 * preview. */
	if( img->slide_cur_frame == img->slide_nr_frames )
	{
		if( img_prepare_pixbufs( img) )
		{
			gchar *string;

			img_calc_next_slide_time_offset( img, img->export_fps );
			img->export_slide++;

			/* Make dialog more informative */
			if( img->current_slide->duration == 0 )
				string = g_strdup_printf( _("Final transition export progress:") );
			else
				string = g_strdup_printf( _("Slide %d export progress:"),
										  img->export_slide );
			gtk_label_set_label( GTK_LABEL( img->export_label ), string );
			g_free( string );

			img->export_idle_func = (GSourceFunc)img_export_transition;
			img->source_id = g_idle_add( (GSourceFunc)img_export_transition, img );

			img->cur_point = NULL;
		}
		else {
			img_post_export(img);
		}

		return( FALSE );
	}
	gchar   string[10];

	/* Draw frames until we have enough of them to fill slide duration gap. */
	
	 img_render_still_frame( img, img->export_fps );

	/* Increment global frame counter and update progress bar */
	img->still_counter++;
	img->slide_cur_frame++;
	img->displayed_frame++;

	/* CLAMPS are needed here because of the loosy conversion when switching
	 * from floating point to integer arithmetics. */
	export_progress = CLAMP( (gdouble)img->slide_cur_frame /
									  img->slide_nr_frames, 0, 1 );
	snprintf( string, 10, "%.2f%%", export_progress * 100 );
	gtk_progress_bar_set_fraction( GTK_PROGRESS_BAR( img->export_pbar1 ),
								   export_progress );
	gtk_progress_bar_set_text( GTK_PROGRESS_BAR( img->export_pbar1 ), string );

	export_progress = CLAMP( (gdouble)img->displayed_frame /
									  img->total_nr_frames, 0, 1 );
	snprintf( string, 10, "%.2f%%", export_progress * 100 );
	gtk_progress_bar_set_fraction( GTK_PROGRESS_BAR( img->export_pbar2 ),
								   export_progress );
	gtk_progress_bar_set_text( GTK_PROGRESS_BAR( img->export_pbar2 ), string );
	{ gchar *pc = g_strdup_printf( "%d%%", (gint)( export_progress * 100 ) );
	  gtk_label_set_text( GTK_LABEL( img->export_percent_label ), pc ); g_free( pc ); }

	/* Update the elapsed time */
	img->elapsed_time = g_timer_elapsed(img->elapsed_timer, NULL);  
	dummy = img_convert_seconds_to_time( (gint) img->elapsed_time);
	gtk_label_set_text(GTK_LABEL(img->elapsed_time_label), dummy);
	g_free(dummy);
	
	/* Draw every 10th frame of animation on screen 
	if( img->displayed_frame % 10 == 0 )
		gtk_widget_queue_draw( img->image_area );*/

	return( TRUE );
}

/*
 * img_export_pause_unpause:
 * @img:
 *
 * Temporarily disconnect export functions. This doesn't stop ffmpeg!!!
 */
static void
img_export_pause_unpause( GtkToggleButton   *button,
						  img_window_struct *img )
{
	if( gtk_toggle_button_get_active( button ) )
	{
		/* Pause export */
		g_source_remove( img->source_id );
		g_timer_stop(img->elapsed_timer);
	}
	else
	{
		img->source_id = g_idle_add(img->export_idle_func, img);
		g_timer_continue(img->elapsed_timer);
	}
}

void
img_render_transition_frame( img_window_struct *img )
{
	ImgStopPoint  point = { 0, 0, 0, 1.0 }; /* Default point */
	gdouble       progress;
	cairo_t      *cr;

	/* Do image composing here and place result in exported_image */
	
	/* Create first image
	 * this is a dirt hack to have Photeko use the image_from painted
	 * with the second color set in the empty slide fade gradient */
	if (img->current_slide->o_filename && img->gradient_slide)
	{
		cr = cairo_create( img->image_from );
		cairo_set_source_rgb(cr,	img->g_stop_color[0],
									img->g_stop_color[1],
									img->g_stop_color[2]);
		cairo_paint( cr );
	}
	else
	{
		cr = cairo_create( img->image_from );
		if (img->current_slide->gradient != 3)
			img_draw_image_on_surface( cr, img_frame_w(img), img->image1,
								( img->point1 ? img->point1 : &point ), img );
	}
#if 0
	/* Render subtitle if present */
	if( img->current_slide->subtitle )
	{
		gdouble       progress;     /* Text animation progress */
		ImgStopPoint *p_draw_point; 

		progress = (gdouble)img->cur_text_frame / ( img->no_text_frames - 1 );
		progress = CLAMP( progress, 0, 1 );
		img->cur_text_frame++;

		p_draw_point = ( img->point1 ? img->point1 : &point );

		img_render_subtitle( img,
							 cr,
							 img_frame_w(img),
							 img_frame_h(img),
							 1.0,
							 img->current_slide->position,
							 p_draw_point->zoom,
							 p_draw_point->offx,
							 p_draw_point->offy,
							 img->current_slide->subtitle,
							 img->current_slide->font_desc,
							 img->current_slide->font_color,
							 img->current_slide->anim,
							 FALSE,
							 FALSE,
							 progress );
	}
#endif
	cairo_destroy( cr );

	/* Create second image */
	cr = cairo_create( img->image_to );
	if (img->current_slide->gradient != 3)
		img_draw_image_on_surface( cr, img_frame_w(img), img->image2,
							   ( img->point2 ? img->point2 : &point ), img );
	/* FIXME: Add subtitles here */
	cairo_destroy( cr );

	/* Compose them together */
	progress = (gdouble)img->slide_cur_frame / ( img->slide_trans_frames - 1 );
	cr = cairo_create( img->exported_image );
	cairo_save( cr );
	/* the classic wipes move at constant speed and feel abrupt: give them a soft start and stop
	 * (the Modern and Cinematic ones, ids 100 and up, are already eased) */
	if( img->current_slide->transition_id >= 0 && img->current_slide->transition_id < 100 )
		progress = progress * progress * ( 3.0 - 2.0 * progress );
	img->current_slide->render( cr, img->image_from, img->image_to, progress );
	cairo_restore( cr );

	/* Title layers (T1, T2): they run on their own clock, across the transitions */
	img_layers_render( cr, img_frame_w(img), img_frame_h(img), img_frame_time( img ) );
	img_logos_draw( cr, img_frame_w(img), img_frame_h(img), img_frame_time( img ) );
	
	/* Export frame */
	if (img->export_is_running && export_frame_wanted( img )) {
		gboolean ok = img_export_frame_to_ppm( img->exported_image, img->file_desc );
		if (!ok) {
		    img_fail_export(img, "Error while exporting frame to ppm: errno=%d", errno);
		}
	}

	cairo_destroy( cr );
}

void
img_render_still_frame( img_window_struct *img,
						gdouble            rate )
{
	cairo_t      *cr;
	ImgStopPoint *p_draw_point;                  /* Pointer to current sp */
	ImgStopPoint  draw_point = { 0, 0, 0, 1.0 }; /* Calculated stop point */

	/* If no stop points are specified, we simply draw img->image2 with default
	 * stop point on each frame.
	 *
	 * If we have only one stop point, we draw img->image2 on each frame
	 * properly scaled, with no movement.
	 *
	 * If we have more than one point, we draw movement from point to point.
	 */
	switch( img->current_slide->no_points )
	{
		case( 0 ): /* No stop points */
			p_draw_point = &draw_point;
			break;

		case( 1 ): /* Single stop point */
			p_draw_point = (ImgStopPoint *)img->current_slide->points->data;
			break;

		default:   /* Many stop points */
			{
				ImgStopPoint *point1,
							 *point2;
				gdouble       progress;
				GList        *tmp;

				if( ! img->cur_point )
				{
					/* This is initialization */
					img->cur_point = img->current_slide->points;
					point1 = (ImgStopPoint *)img->cur_point->data;
					img->still_offset = point1->time;
					img->still_max = img->still_offset * rate;
					img->still_counter = 0;
					img->still_cmlt = 0;
				}
				else if( img->still_counter == img->still_max )
				{
					/* This is advancing to next point */
					img->cur_point = g_list_next( img->cur_point );
					point1 = (ImgStopPoint *)img->cur_point->data;
					img->still_offset += point1->time;
					img->still_cmlt += img->still_counter;
					img->still_max = img->still_offset * rate -
									 img->still_cmlt;
					img->still_counter = 0;
				}

				point1 = (ImgStopPoint *)img->cur_point->data;
				tmp = g_list_next( img->cur_point );
				if( tmp )
				{
					point2 = (ImgStopPoint *)tmp->data;
					progress = (gdouble)img->still_counter /
										( img->still_max - 1);
					img_calc_current_ken_point( &draw_point, point1, point2,
												progress, 0 );
					p_draw_point = &draw_point;
				}
				else
					p_draw_point = point1;
			}
			break;
	}

	/* Clip slides: next frame of the clip goes into image2 */
	if( img->current_slide->video_path )
		img_video_next_frame( img, rate );

	if( img->skip_render )
		return;

	/* Paint surface */
	cr = cairo_create( img->exported_image );
	if (img->current_slide->gradient == 3)
		img_draw_image_on_surface( cr, img_frame_w(img), img->image_to,
							   p_draw_point, img );
	else
		img_draw_image_on_surface( cr, img_frame_w(img), img->image2,
							   p_draw_point, img );

	/* Festive effect (snow, confetti, fireworks...) goes under the text */
	img_festive_render( cr, img_frame_w(img), img_frame_h(img), img->current_slide,
						( img->slide_cur_frame - img->slide_trans_frames ) / rate,
						img->slide_still_frames / rate );

	/* Title layers (templates and clip lower thirds) at this moment of the video */
	(void)rate;
	img_layers_render( cr, img_frame_w(img), img_frame_h(img), img_frame_time( img ) );

	/* Logo */
	img_logos_draw( cr, img_frame_w(img), img_frame_h(img), img_frame_time( img ) );

	/* Render subtitle if present */
	if( img->current_slide->subtitle )
	{
		gdouble progress; /* Text animation progress */

		progress = (gdouble)img->cur_text_frame / ( img->no_text_frames - 1 );
		progress = CLAMP( progress, 0, 1 );
		img->cur_text_frame++;

		img_render_subtitle( img,
							 cr,
							 img_frame_k( img ),
							 img->current_slide->posX,
							 img->current_slide->posY,
							 img->current_slide->subtitle_angle,
							 img->current_slide->alignment,
							 p_draw_point->zoom,
							 p_draw_point->offx,
							 p_draw_point->offy,
							 FALSE,
							 FALSE,
							 progress );
	}

	/* Export frame */
	if (img->export_is_running && export_frame_wanted( img )) {
		gboolean ok = img_export_frame_to_ppm( img->exported_image, img->file_desc );
		if (!ok) {
		    img_fail_export(img, "Error while exporting frame to ppm: errno=%d", errno);
		}
	}


	/* Destroy drawing context */
	cairo_destroy( cr );
}

/* Writes len bytes of buffer into file_desc in several tries if
 * necessary. Also retries if EAGAIN is encountered.
 * Resets errno, returns false when an error happened and is set in
 * errno.
 * */
gboolean safe_write(gint file_desc, const gchar* buffer, gsize len) {
    gsize n = 0;
    errno = 0;
    while (n < len && (errno == EAGAIN || !errno)) {
	n += write(file_desc, buffer+n, len-n);
    }
    if (errno) {
	return FALSE;
    }
    return TRUE;
}


static gboolean
img_export_frame_to_ppm( cairo_surface_t *surface,
						 gint             file_desc )
{
	gint            width, height, stride, row, col;
	guchar         *data, *pix;
	gchar          *header;

	guchar         *buffer, *tmp;
	gint            buf_size;
	gboolean	ok;

	/* Image info and pixel data */
	width  = cairo_image_surface_get_width( surface );
	height = cairo_image_surface_get_height( surface );
	stride = cairo_image_surface_get_stride( surface );
	pix    = cairo_image_surface_get_data( surface );

	/* Output PPM file header information:
	 *   - P6 is a magic number for PPM file
	 *   - width and height are image's dimensions
	 *   - 255 is number of colors
	 * */
	header = g_strdup_printf( "P6\n%d %d\n255\n", width, height );

	ok = safe_write( file_desc, header, sizeof( gchar ) * strlen( header ) );
	g_free( header );
	if (!ok) {
	    g_message("Could not write full ppm header: %s", strerror(errno));
	    return FALSE;
	}

	/* PRINCIPLES BEHING EXPORT LOOP
	 *
	 * Cairo surface data is composed of height * stride 32-bit numbers. The
	 * actual data for displaying image is inside height * width boundary,
	 * and each pixel is represented with 1 32-bit number.
	 *
	 * In CAIRO_FORMAT_ARGB32, first 8 bits contain alpha value, second 8
	 * bits red value, third green and fourth 8 bits blue value.
	 *
	 * In CAIRO_FORMAT_RGB24, groups of 8 bits contain values for red, green
	 * and blue color respectively. Last 8 bits are unused.
	 *
	 * Since guchar type contains 8 bits, it's usefull to think of cairo
	 * surface as a height * stride gropus of 4 guchars, where each guchar
	 * holds value for each color. And this is the principle behing my method
	 * of export.
	 * */

	/* Output PPM data */
	buf_size = sizeof( guchar ) * width * height * 3;
	buffer = g_slice_alloc( buf_size );
	tmp = buffer;
	data = pix;
	for( row = 0; row < height; row++ )
	{
		data = pix + row * stride;

		for( col = 0; col < width; col++ )
		{
			/* Output data. This is done differenty on little endian
			 * and big endian machines. */
#if G_BYTE_ORDER == G_LITTLE_ENDIAN
			/* Little endian machine sees pixel data as being stored in
			 * BGRA format. This is why we skip the last 8 bit group and
			 * read the other three groups in reverse order. */
			tmp[0] = data[2];
			tmp[1] = data[1];
			tmp[2] = data[0];
#elif G_BYTE_ORDER == G_BIG_ENDIAN
			tmp[0] = data[1];
			tmp[1] = data[2];
			tmp[2] = data[3];
#endif
			data += 4;
			tmp  += 3;
		}
	}
	ok = safe_write( file_desc, (gchar *)buffer, buf_size );
	if (!ok) {
	    g_message("Could not write full ppm image: %s", strerror(errno));
	    return FALSE;
	}
	g_slice_free1( buf_size, buffer );
	return TRUE;
}

/* ****************************************************************************
 * Exporter function
 *
 * This is the function that will be called when user selects export format.
 *
 * There is one function for all formats, data is stored in video_format_list
 * (new_slideshow.c). If you wish to add a new format, have a look at 
 * video_format_list.
 *
 * The exporter function receives a pointer to main img_window_struct structure,
 * from which it calculates appropriate ffmpeg export string.
 *
 * Structure, passed in as a parameter, should be treated like read-only
 * information source. Exceptions to this rule is the export_cmd_line field.
 *
 * For example, if we spawn ffmpeg with "-r 25" in it's cmd line, export_fps
 * should be set to 25. This will ensure that ffmpeg will receive proper amount
 * of data to fill the video with frames.
 *
 * String should be newly allocated using g_strdup(_printf)? functions, since
 * export framework will try to free it using g_free. It should also contain
 * placeholder named <#AUDIO#>, which will be in next stage replaced by real
 * path to newly produced audio file (at this stage, we don't have any).
 * ************************************************************************* */

/* The zone ended: the rest of the timeline is not needed */
static gboolean
img_zone_finish( img_window_struct *img )
{
	if( img->export_is_running > 3 )
		img_post_export( img );
	return( FALSE );
}

static void img_exporter_run( img_window_struct *img );

void img_exporter (GtkWidget * UNUSED(button), img_window_struct *img )
{
	gif_mode = FALSE;
	img_exporter_run( img );
}

/* Menu: Export an animated GIF */
void img_export_gif( GtkWidget * UNUSED(item), img_window_struct *img )
{
	gif_mode = TRUE;
	img_exporter_run( img );
	gif_mode = FALSE;
}

static void img_exporter_run( img_window_struct *img )
{
	gchar          *cmd_line, *bitrate_cmd, *aspect_ratio_cmd, *audio_filter;
	const gchar    *filename;
	GtkWidget      *dialog;
	GtkEntry       *entry;
	GtkWidget      *vbox;

	/* This function call should be the first thing exporter does, since this
	 * function will take some preventive measures and also switches mode into
	 * preview if needed. */
    /* FIXME: change with a gtk_file_chooser ? */
	dialog = img_create_export_dialog( img, _(video_format_list[img->video_format_index].name),
									   GTK_WINDOW( img->photeko_window ),
									   &entry, &vbox );

	/* If dialog is NULL, abort. */
	if( dialog == NULL )
		return;

	gtk_widget_show_all (dialog );

    /* Run dialog and abort if needed */
	if ( gtk_dialog_run( GTK_DIALOG( dialog ) ) != GTK_RESPONSE_ACCEPT )
	{
		gtk_widget_destroy( dialog );
		return;
	}

    if (gtk_entry_get_text_length (entry) == 0) /* No filename given */
    {
        gtk_widget_destroy( dialog );
        return;
    }

    filename = gtk_entry_get_text( entry );
	g_free( export_out_path );
	export_out_path = g_strdup( filename );

	/* Only the marked zone? */
	zone_on = FALSE;
	zone_done = FALSE;
	if( zone_check && gtk_check_button_get_active( GTK_CHECK_BUTTON( zone_check ) ) )
	{
		zone_a = *(gdouble *)g_object_get_data( G_OBJECT( zone_check ), "a" );
		zone_b = MIN( *(gdouble *)g_object_get_data( G_OBJECT( zone_check ), "b" ), img->total_secs );
		zone_on = zone_b > zone_a + 0.1;
	}

	/* User is serious, so we better prepare ffmepg command line;) */
	img->export_is_running = 1;

    if (NULL != video_format_list[img->video_format_index].aspect_ratio_list)
        aspect_ratio_cmd = g_strdup_printf("%s%s",
                    img->ffmpeg_aspect_ratio_cmd,
                    video_format_list[img->video_format_index].aspect_ratio_list[img->aspect_ratio_index].ffmpeg_option);
    else
        aspect_ratio_cmd = g_strdup("");

    if (NULL != video_format_list[img->video_format_index].bitratelist)
    {
        /* Plain values ("2048k") are video bitrates, values starting with
         * '-' are complete quality options ("-crf 22"). */
        const gchar *qv = video_format_list[img->video_format_index].bitratelist[img->bitrate_index].value;
        if (qv[0] == '-')
            bitrate_cmd = g_strdup(qv);
        else
            bitrate_cmd = g_strdup_printf("-b:v %s", qv);
    }
    else {
        bitrate_cmd = g_strdup("");
    }


	/* Loudness normalization (EBU R128 / streaming platforms: about -16 LUFS,
	 * true peak -1.5 dB). Only applies when there is audio. */
	audio_filter = g_strdup( img->normalize_audio ?
				"-af loudnorm=I=-16:TP=-1.5:LRA=11 " : "" );

	if( gif_mode )
	{
		/* One pass: the palette is made from the whole GIF, then used */
		gint gw = gif_widths[MAX( 0, gtk_combo_box_get_active( GTK_COMBO_BOX( gif_w_combo ) ) )];
		gint gf = gif_rates[MAX( 0, gtk_combo_box_get_active( GTK_COMBO_BOX( gif_fps_combo ) ) )];

		gw = MIN( gw, img->video_size[0] );
		cmd_line = g_strdup_printf( "%s -f image2pipe -c:v ppm -framerate %d/%d -i pipe: <#AUDIO#> -y -an "
					"-vf \"fps=%d,scale=%d:-2:flags=lanczos,split[a][b];[a]palettegen=stats_mode=diff[p];"
					"[b][p]paletteuse=dither=bayer:bayer_scale=4:diff_mode=rectangle\" "
					"-loop 0 -f gif \"%s\"",
					img->encoder_name,
					video_format_list[img->video_format_index].fps_list[img->fps_index].numerator,
					video_format_list[img->video_format_index].fps_list[img->fps_index].denominator,
					gf, gw, filename );
	}
	else
	cmd_line = g_strdup_printf("%s -f image2pipe -c:v ppm "
				"-framerate %d/%d "
				"-i pipe: <#AUDIO#> "
				"-y "                   /* overwrite output */
                "%s "                   /* framerate option */
                "%s "                   /* ffmpeg option */
                "%s "                   /* audio filter */
                "-s %dx%d "             /* size */
                "%s "                   /* aspect ratio */
                "%s "                   /* Bitrate */
                "%s "
                "\"%s\"",               /*filename */
                 img->encoder_name,
                video_format_list[img->video_format_index].fps_list[img->fps_index].numerator,
                video_format_list[img->video_format_index].fps_list[img->fps_index].denominator,
                video_format_list[img->video_format_index].fps_list[img->fps_index].ffmpeg_option,
                video_format_list[img->video_format_index].ffmpeg_option,
                audio_filter,
                img->video_size[0], img->video_size[1],
                aspect_ratio_cmd,
                bitrate_cmd,
                " -metadata comment=\"Made with Photeko " VERSION "\"",
                filename);
	img->export_cmd_line = cmd_line;

	/* Initiate stage 2 of export - audio processing */
	g_idle_add( (GSourceFunc)img_prepare_audio, img );

    g_free(aspect_ratio_cmd);
    g_free(bitrate_cmd);
    g_free(audio_filter);
	gtk_widget_destroy( dialog );
}


/* Test ffmpeg abilities */
void test_ffmpeg(img_window_struct *img)
{
    gchar *ffmpeg_test_result = NULL;
    gchar *argv[] = { img->encoder_name, "-hide_banner", "-filters", NULL };

    img_message(img, FALSE, "Testing ffmpeg abilities with \"ffmpeg -filters\" ... ");

    g_spawn_sync(NULL, argv, NULL,
                 G_SPAWN_STDERR_TO_DEV_NULL|G_SPAWN_SEARCH_PATH,
                 NULL, NULL,
                 &ffmpeg_test_result, NULL,
                 NULL, NULL);
    if (NULL != ffmpeg_test_result && NULL != g_strrstr(ffmpeg_test_result, "setdar"))
    {
        img_message(img, FALSE, "setdar found!\n");
        img->ffmpeg_aspect_ratio_cmd = "-vf setdar=";
    }
    else
    {
        img_message(img, FALSE, "setdar not found!\n");
        img->ffmpeg_aspect_ratio_cmd = "-aspect ";
    }
    g_free(ffmpeg_test_result);
}


/* ****************************************************************************
 * Subtitles (.srt) export
 *
 * The text of each slide becomes one subtitle shown while the slide is on
 * screen. Useful for accessibility, for platforms that accept a separate
 * subtitle file (YouTube, Vimeo, Moodle...) and for academic work.
 * ************************************************************************* */

/* Plain text of a slide subtitle (rich text markup removed). Free with g_free */
static gchar *
img_slide_plain_text( slide_struct *slide )
{
	const gchar *start, *end;
	GString     *out;
	gchar       *raw, *res;
	const gchar *p;

	if( ! slide->subtitle )
		return( NULL );

	if( ! strstr( (const gchar *)slide->subtitle, "GTKTEXTBUFFERCONTENTS-0001" ) )
	{
		/* Plain text: nothing to strip */
		res = g_strstrip( g_strdup( (const gchar *)slide->subtitle ) );
		if( ! *res )
		{
			g_free( res );
			return( NULL );
		}
		return( res );
	}
	else
	{
		start = strstr( (const gchar *)slide->subtitle, "<text>" );
		if( ! start )
			return( NULL );
		start += 6;
		end = strstr( start, "</text>" );
		raw = end ? g_strndup( start, end - start ) : g_strdup( start );
	}

	/* Drop tags, decode entities */
	out = g_string_new( NULL );
	for( p = raw; *p; p++ )
	{
		if( *p == '<' )
		{
			const gchar *gt = strchr( p, '>' );
			if( gt ) { p = gt; continue; }
		}
		else if( *p == '&' )
		{
			if( g_str_has_prefix( p, "&lt;" ) )   { g_string_append_c( out, '<' );  p += 3; continue; }
			if( g_str_has_prefix( p, "&gt;" ) )   { g_string_append_c( out, '>' );  p += 3; continue; }
			if( g_str_has_prefix( p, "&amp;" ) )  { g_string_append_c( out, '&' );  p += 4; continue; }
			if( g_str_has_prefix( p, "&quot;" ) ) { g_string_append_c( out, '"' );  p += 5; continue; }
			if( g_str_has_prefix( p, "&apos;" ) ) { g_string_append_c( out, '\'' ); p += 5; continue; }
		}
		g_string_append_c( out, *p );
	}
	g_free( raw );

	res = g_strstrip( g_string_free( out, FALSE ) );
	if( ! *res )
	{
		g_free( res );
		return( NULL );
	}
	return( res );
}

static void
img_srt_time( GString *s, gdouble t )
{
	gint ms = (gint)( t * 1000.0 + 0.5 );
	g_string_append_printf( s, "%02d:%02d:%02d,%03d",
							ms / 3600000, ( ms / 60000 ) % 60,
							( ms / 1000 ) % 60, ms % 1000 );
}

/* Returns the number of subtitles written, or -1 on error */
gint
img_export_srt( img_window_struct *img, const gchar *filename )
{
	GtkTreeModel *model = GTK_TREE_MODEL( img->thumbnail_model );
	GtkTreeIter   iter;
	GString      *srt = g_string_new( NULL );
	gdouble       offset = 0;
	gint          n = 0;
	GError       *error = NULL;
	gboolean      next;

	for( next = gtk_tree_model_get_iter_first( model, &iter );
		 next;
		 next = gtk_tree_model_iter_next( model, &iter ) )
	{
		slide_struct *slide;
		gchar        *text;

		gtk_tree_model_get( model, &iter, 1, &slide, -1 );
		text = img_slide_plain_text( slide );
		if( text )
		{
			n++;
			g_string_append_printf( srt, "%d\n", n );
			img_srt_time( srt, offset );
			g_string_append( srt, " --> " );
			img_srt_time( srt, offset + MAX( slide->duration, 0.5 ) );
			g_string_append_printf( srt, "\n%s\n\n", text );
			g_free( text );
		}
		/* Same timeline the exporter uses */
		offset += slide->duration + ( slide->render ? slide->speed : 0 );
	}

	if( n > 0 && ! g_file_set_contents( filename, srt->str, srt->len, &error ) )
	{
		img_message( img, FALSE, "Cannot write %s: %s\n", filename, error->message );
		g_error_free( error );
		n = -1;
	}
	g_string_free( srt, TRUE );
	return( n );
}

void
img_export_srt_dialog( GtkWidget *UNUSED(widget), img_window_struct *img )
{
	GtkWidget *fc, *msg;
	gchar     *name = NULL, *dot;

	fc = gtk_file_chooser_dialog_new( _("Export subtitles (.srt)"),
									  GTK_WINDOW( img->photeko_window ),
									  GTK_FILE_CHOOSER_ACTION_SAVE,
									  "_Cancel", GTK_RESPONSE_CANCEL,
									  "_Save", GTK_RESPONSE_ACCEPT,
									  NULL );
	if( img->project_filename )
	{
		gchar *base = g_path_get_basename( img->project_filename );
		dot = strrchr( base, '.' );
		if( dot ) *dot = 0;
		name = g_strconcat( base, ".srt", NULL );
		g_free( base );
	}
	gtk_file_chooser_set_current_name( GTK_FILE_CHOOSER( fc ),
									   name ? name : "slideshow.srt" );
	g_free( name );

	if( gtk_dialog_run( GTK_DIALOG( fc ) ) == GTK_RESPONSE_ACCEPT )
	{
		gchar *fn = gtk_file_chooser_get_filename( GTK_FILE_CHOOSER( fc ) );
		if( fn )
		{
			gint n;
			gchar *full = g_str_has_suffix( fn, ".srt" ) ? g_strdup( fn )
							: g_strconcat( fn, ".srt", NULL );
			n = img_export_srt( img, full );
			if( n == 0 )
				msg = gtk_message_dialog_new( GTK_WINDOW( img->photeko_window ),
					GTK_DIALOG_MODAL, GTK_MESSAGE_INFO, GTK_BUTTONS_CLOSE, "%s",
					_("No slide has text, so there is nothing to export.") );
			else if( n < 0 )
				msg = gtk_message_dialog_new( GTK_WINDOW( img->photeko_window ),
					GTK_DIALOG_MODAL, GTK_MESSAGE_ERROR, GTK_BUTTONS_CLOSE, "%s",
					_("The subtitle file could not be written.") );
			else
				msg = NULL;
			if( msg )
			{
				gtk_dialog_run( GTK_DIALOG( msg ) );
				gtk_widget_destroy( msg );
			}
			g_free( full );
			g_free( fn );
		}
	}
	gtk_widget_destroy( fc );
}
