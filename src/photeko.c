/*
 *  Copyright (c) 2009 Giuseppe Torelli <colossus73@gmail.com>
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

#include <gtk/gtk.h>
#include <sox.h>

#include "main-window.h"
#include "support.h"
#include "callbacks.h"
#include "export.h"
#include "welcome.h"
#include "undo.h"
#include "effectpacks.h"
#include <string.h>

extern void output_message(unsigned , const char *, const char *, va_list ap);

/* The program's own icon ("photeko"): it is found by the icon theme only when
 * it was installed under a prefix the desktop already searches.  Add the
 * install prefix and, when started from the build tree, the icons folder next
 * to the program, so the logo shows in the window, the dock and "About". */
static void
img_add_icon_paths( void )
{
	GtkIconTheme *theme = gtk_icon_theme_get_for_display( gdk_display_get_default() );
	gchar *exe, *dir;

	if( ! theme )
		return;
	gtk_icon_theme_add_search_path( theme, DATADIR "/icons" );

	/* Started from the build tree: the icons are in ../icons/NxN/photeko.png.
	 * The theme only uses a window icon laid out as hicolor/NxN/apps, so copy
	 * them that way into the user's cache once and search there too. */
	exe = g_file_read_link( "/proc/self/exe", NULL );
	if( exe )
	{
		const gchar *sizes[] = { "16x16", "24x24", "48x48" };
		gchar *cache = g_build_filename( g_get_user_cache_dir(), "photeko", "icons", NULL );
		gboolean any = FALSE;
		guint i;

		dir = g_path_get_dirname( exe );
		for( i = 0; i < G_N_ELEMENTS( sizes ); i++ )
		{
			gchar *src = g_build_filename( dir, "..", "icons", sizes[i], "photeko.png", NULL );
			gchar *dst_dir = g_build_filename( cache, "hicolor", sizes[i], "apps", NULL );
			gchar *dst = g_build_filename( dst_dir, "photeko.png", NULL );
			gchar *data = NULL;
			gsize  len = 0;

			if( g_file_get_contents( src, &data, &len, NULL ) )
			{
				g_mkdir_with_parents( dst_dir, 0755 );
				if( g_file_set_contents( dst, data, len, NULL ) )
					any = TRUE;
				g_free( data );
			}
			g_free( src ); g_free( dst_dir ); g_free( dst );
		}
		if( any )
			gtk_icon_theme_add_search_path( theme, cache );
		g_free( cache );
		g_free( dir );
		g_free( exe );
	}
	gtk_window_set_default_icon_name( "photeko" );
}

int main (int argc, char *argv[])
{
	img_window_struct *img_window;
	gint               welcome = IMG_WELCOME_NEW;
	const gchar       *install_pack = NULL;

	/* photeko --install-pack FILE.zip: installs an effect pack, then starts
	 * as usual (useful to open packs from the file manager) */
	if( argc >= 3 && strcmp( argv[1], "--install-pack" ) == 0 )
	{
		install_pack = argv[2];
		argc = 1;
	}

	img_language_apply();
	#ifdef ENABLE_NLS
  		bindtextdomain (GETTEXT_PACKAGE, PACKAGE_LOCALE_DIR);
  		bind_textdomain_codeset (GETTEXT_PACKAGE, "UTF-8");
  		textdomain (GETTEXT_PACKAGE);
	#endif
	
	/* Needed for the recently used files list and the window class */
	g_set_prgname ("photeko");
	g_set_application_name ("Photeko");
	gtk_init ();
	img_compat_init ();
	img_add_icon_paths ();
	
	sox_globals.output_message_handler = output_message;
	sox_format_init();

	img_window = img_create_window();

	/* Create the GTK rich text tags */
	img_set_text_buffer_tags(img_window);
	
	/* Load the transitions as plugins with GModule */
	img_load_available_transitions(img_window);

	/* Work left by a session that did not end normally (crash, power cut) */
	if( argc <= 1 )
	{
		gchar *when = NULL, *project = NULL;

		if( img_autosave_available( &when, &project ) )
		{
			gchar *msg;

			gtk_window_present( GTK_WINDOW( img_window->photeko_window ) );
			if( project && *project )
			{
				gchar *base = g_path_get_basename( project );
				msg = g_strdup_printf( _("Photeko was not closed normally. Recover the changes to \"%s\" saved automatically at %s"), base, when ? when : "?" );
				g_free( base );
			}
			else
				msg = g_strdup_printf( _("Photeko was not closed normally. Recover the video saved automatically at %s"), when ? when : "?" );
			if( img_ask_user_confirmation( img_window, msg ) == GTK_RESPONSE_OK )
			{
				img_autosave_recover( img_window, project );
				welcome = IMG_WELCOME_RECOVERED;
			}
			else
				img_autosave_discard();
			g_free( msg );
		}
		g_free( when );
		g_free( project );
	}

	/* Without a project on the command line, ask what kind of video to make */
	if( argc <= 1 && welcome != IMG_WELCOME_RECOVERED )
		welcome = img_welcome_run( img_window );
	if( welcome == IMG_WELCOME_QUIT )
	{
		sox_format_quit();
		return 0;
	}

	gtk_window_present( GTK_WINDOW( img_window->photeko_window ) );
	img_set_statusbar_message(img_window,0);

	if( install_pack )
	{
		gchar *err = NULL;

		if( img_effect_pack_install( img_window, install_pack, TRUE, &err ) )
			img_effect_packs_dialog( NULL, img_window );
		else if( err )
		{
			GtkWidget *d = gtk_message_dialog_new( GTK_WINDOW( img_window->photeko_window ), GTK_DIALOG_MODAL,
												   GTK_MESSAGE_ERROR, GTK_BUTTONS_OK, "%s", err );
			img_message( img_window, TRUE, "%s\n", err );
			gtk_dialog_run( GTK_DIALOG( d ) );
			gtk_widget_destroy( d );
		}
		g_free( err );
	}

	/*read the project filename passed in argv*/
 	if (argc > 1 )
	{
		img_load_slideshow( img_window, argv[1] );
	}
	else if( welcome == IMG_WELCOME_OPEN )
		img_choose_slideshow_filename( GTK_WIDGET( img_window->open_button ), img_window );

    test_ffmpeg(img_window);
	img_autosave_start( img_window );

	gtk_main ();

	sox_format_quit();
	g_free(img_window);
	return 0;
}

