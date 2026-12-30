/*
 *  Copyright (c) 2009-2019 Giuseppe Torelli <colossus73@gmail.com>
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

#include "musicmix.h"
#include "support.h"
#include "timeline.h"
#include "audio.h"
#include "video_formats.h"
#include "video.h"
#include "template.h"
#include <glib/gstdio.h>
#ifdef __linux__
#include <sys/prctl.h>
#endif
#include <signal.h>

/* The sound player stops if Photeko closes (even if it crashes) */
static void
child_die_with_parent( gpointer d )
{
	(void)d;
#ifdef __linux__
	prctl( PR_SET_PDEATHSIG, SIGTERM );
#endif
}

/* The preview's sound player ended: collect it */
static void
player_exited( GPid pid, gint status, img_window_struct *img )
{
	(void)status;
	if( img->play_child_pid == pid )
		img->play_child_pid = 0;
	g_spawn_close_pid( pid );
}

extern gchar *img_get_audio_filetype(gchar *);
static gboolean img_plugin_is_loaded(img_window_struct *, GModule *);

GtkWidget *img_load_icon(gchar *filename, GtkIconSize size)
{
    GtkWidget *file_image;
	gchar *path;
	GdkPixbuf *file_pixbuf = NULL;

	path = g_strconcat(DATADIR, "/photeko/pixmaps/",filename,NULL);
	file_pixbuf = gdk_pixbuf_new_from_file(path,NULL);
	g_free (path);

	if (file_pixbuf == NULL)
		file_image = gtk_image_new_from_icon_name("image-missing", size);
    else
	{
		file_image = gtk_image_new_from_pixbuf(file_pixbuf);
	    g_object_unref (file_pixbuf);
	}
    return file_image;
}

gchar *img_convert_seconds_to_time(gint total_secs)
{
	gint h, m, s;

	h =  total_secs / 3600;
	m = (total_secs % 3600) / 60;
	s =  total_secs - (h * 3600) - (m * 60);
	return g_strdup_printf("%02d:%02d:%02d", h, m, s);
}

static void
sens_cell_func( GtkCellLayout   * UNUSED(layout),
				GtkCellRenderer *cell,
				GtkTreeModel    *model,
				GtkTreeIter     *iter,
				gpointer         UNUSED(data) )
{
	gboolean sensitive = ! gtk_tree_model_iter_has_child( model, iter );
	g_object_set( cell, "sensitive", sensitive, NULL );
}

GtkWidget *_gtk_combo_box_new_text(gboolean pointer)
{
	GtkWidget *combo_box;
	GtkCellRenderer *cell;
	GtkListStore *list;
	GtkTreeStore *tree;
	GtkTreeModel *model;

	if (pointer)
	{
		tree = gtk_tree_store_new( 7, GDK_TYPE_PIXBUF,
									  G_TYPE_STRING,
									  G_TYPE_POINTER,
									  G_TYPE_INT,
									  GDK_TYPE_PIXBUF_ANIMATION,
									  G_TYPE_BOOLEAN,
									  G_TYPE_STRING );
		model = GTK_TREE_MODEL( tree );

		combo_box = gtk_combo_box_new_with_model (model);
		g_object_unref (G_OBJECT( model ));
		cell = img_cell_renderer_anim_new ();
		gtk_cell_layout_pack_start( GTK_CELL_LAYOUT( combo_box ), cell, FALSE );
		gtk_cell_layout_set_attributes( GTK_CELL_LAYOUT (combo_box), cell,
										"anim", 4,
										NULL );
		gtk_cell_layout_set_cell_data_func( GTK_CELL_LAYOUT( combo_box ), cell,
											sens_cell_func, NULL, NULL );
		
		cell = gtk_cell_renderer_text_new ();
		gtk_cell_layout_pack_start (GTK_CELL_LAYOUT (combo_box), cell, TRUE);
		gtk_cell_layout_set_attributes (GTK_CELL_LAYOUT (combo_box), cell,
										"text", 1,
										NULL);
		gtk_cell_layout_set_cell_data_func( GTK_CELL_LAYOUT( combo_box ), cell,
											sens_cell_func, NULL, NULL );
		g_object_set(cell, "ypad", (guint)0, NULL);
	}
	else
	{
		list = gtk_list_store_new (1, G_TYPE_STRING);
		model = GTK_TREE_MODEL( list );
		
		combo_box = gtk_combo_box_new_with_model (model);
		g_object_unref (G_OBJECT( model ));

		cell = gtk_cell_renderer_text_new ();
		gtk_cell_layout_pack_start (GTK_CELL_LAYOUT (combo_box), cell, TRUE);
		gtk_cell_layout_set_attributes (GTK_CELL_LAYOUT (combo_box), cell,
										"text", 0,
										NULL);
		g_object_set(cell, "ypad", (guint)0, NULL);
	}

	return combo_box;
}

void img_set_fadeout_duration(img_window_struct *img_struct, gint duration)
{
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(img_struct->fadeout_duration), duration);
    img_struct->audio_fadeout = duration;
}

void img_set_statusbar_message(img_window_struct *img_struct, gint selected)
{
	gchar *message = NULL;
	gchar *total_slides = NULL;

	if (img_struct->slides_nr == 0)
	{
		message = g_strdup_printf(
				ngettext( "Welcome to Photeko - %d transition loaded.",
						  "Welcome to Photeko - %d transitions loaded.",
						  img_struct->nr_transitions_loaded ),
				img_struct->nr_transitions_loaded );
		gtk_statusbar_push( GTK_STATUSBAR( img_struct->statusbar ),
							img_struct->context_id, message );
		g_free( message );
		gtk_label_set_text( GTK_LABEL( img_struct->total_slide_number_label ), NULL );
		gtk_icon_view_set_columns (GTK_ICON_VIEW (img_struct->thumbnail_iconview), -1);
	}
	else 
	{
		total_slides = g_strdup_printf("%d",img_struct->slides_nr);
		gtk_label_set_text(GTK_LABEL(img_struct->total_slide_number_label),total_slides);
	    if (selected)
			message = g_strdup_printf( ngettext( "%d slide selected",
						"%d slides selected",
						selected ), selected);
		else
			message = g_strdup_printf( ngettext( "%d slide loaded %s",
						"%d slides loaded %s",
						img_struct->slides_nr ),
					img_struct->slides_nr,
					_(" - Use the CTRL key to select/unselect "
						"or SHIFT for multiple select") );
		gtk_statusbar_push( GTK_STATUSBAR( img_struct->statusbar ),
							img_struct->context_id, message );
		gtk_icon_view_set_columns (GTK_ICON_VIEW (img_struct->thumbnail_iconview), img_struct->slides_nr + 1);
		g_free(total_slides);
		g_free(message);
	}
}

/* ---- Locations of plugins and icons ----------------------------------
 * The compile time prefix is tried first; the other places make the program
 * work when it was moved, installed with another prefix or packaged. */
static void img_add_unique_dir( GPtrArray *array, gchar *dir )
{
	gchar *canon = g_canonicalize_filename( dir, NULL );
	guint  i;

	g_free( dir );
	for( i = 0; i < array->len; i++ )
		if( ! g_strcmp0( g_ptr_array_index( array, i ), canon ) )
		{
			g_free( canon );
			return;
		}
	g_ptr_array_add( array, canon );
}

static gchar *img_exe_dir( void )
{
	gchar *exe = g_file_read_link( "/proc/self/exe", NULL );
	gchar *dir = NULL;

	if( exe )
	{
		dir = g_path_get_dirname( exe );
		g_free( exe );
	}
	return dir;
}

static gchar **img_search_dirs( const gchar *compiled, const gchar *exe_rel,
								const gchar *sys_rel, const gchar *home_rel,
								const gchar *devel, const gchar *exe_devel )
{
	GPtrArray *a = g_ptr_array_new();
	gchar     *exe = img_exe_dir();

	/* Running straight from the build tree (src/photeko): its own files come
	 * first, so an older installed copy never hides what was just built */
	if( exe && exe_devel )
	{
		gchar *d = g_build_filename( exe, "..", exe_devel, NULL );
		if( g_file_test( d, G_FILE_TEST_IS_DIR ) )
			img_add_unique_dir( a, d );
		else
			g_free( d );
	}
	if( compiled )
		img_add_unique_dir( a, g_strdup( compiled ) );
	if( exe )
		img_add_unique_dir( a, g_build_filename( exe, "..", exe_rel, NULL ) );
	img_add_unique_dir( a, g_build_filename( "/usr/local", sys_rel, NULL ) );
	img_add_unique_dir( a, g_build_filename( "/usr", sys_rel, NULL ) );
	img_add_unique_dir( a, g_build_filename( g_get_home_dir(), ".photeko", home_rel, NULL ) );
	if( devel )
		img_add_unique_dir( a, g_strdup( devel ) );
	/* Running straight from the build tree (src/photeko) */
	if( exe && exe_devel )
		img_add_unique_dir( a, g_build_filename( exe, "..", exe_devel, NULL ) );
	g_free( exe );
	g_ptr_array_add( a, NULL );
	return (gchar **)g_ptr_array_free( a, FALSE );
}

static gint
img_plugin_name_cmp( gconstpointer a, gconstpointer b )
{
	gboolean ma = g_str_has_prefix( a, "modern." );
	gboolean mb = g_str_has_prefix( b, "modern." );

	if( ma != mb )
		return( ma ? -1 : 1 );
	return( g_strcmp0( a, b ) );
}

/* Puts the transitions of an opened plugin in the list. FALSE when its family
 * is already there (the same plugin found in another folder). */
static GHashTable *pack_families = NULL;

void
img_pack_family_note( const gchar *name )
{
	if( ! pack_families )
		pack_families = g_hash_table_new_full( g_str_hash, g_str_equal, g_free, NULL );
	g_hash_table_add( pack_families, g_strdup( name ) );
}

gboolean
img_is_pack_family( const gchar *name )
{
	return( pack_families && name && g_hash_table_contains( pack_families, name ) );
}

static gboolean
img_register_plugin( img_window_struct *img, GtkTreeStore *model, GModule *module,
					 gchar **pixmap_dirs, gboolean *icon_errp )
{
	GtkTreeIter piter, citer;
	gpointer    address;
	gboolean    icon_error_reported = *icon_errp;
	void (*plugin_set_name)(gchar **, gchar ***);

		gchar  *name,
			  **trans,
			  **bak;

		/* Obtain the name from the plugin function */
		g_module_symbol( module, "img_get_plugin_info",
						 (void *)&plugin_set_name);
		plugin_set_name( &name, &trans );

		/* The same family found in another folder (installed and build
		 * copies): keep the first one only */
		{
			GtkTreeIter it;
			gboolean    dup = FALSE, ok;

			for( ok = gtk_tree_model_get_iter_first( GTK_TREE_MODEL( model ), &it ); ok && ! dup;
				 ok = gtk_tree_model_iter_next( GTK_TREE_MODEL( model ), &it ) )
			{
				gchar *gn = NULL;
				gtk_tree_model_get( GTK_TREE_MODEL( model ), &it, 1, &gn, -1 );
				dup = gtk_tree_model_iter_has_child( GTK_TREE_MODEL( model ), &it ) && ! g_strcmp0( gn, name );
				g_free( gn );
			}
			if( dup )
			{
				g_free( trans );
				return( FALSE );
			}
		}
		
		/* families of effect packs (numbers from 1000) are listed after
		 * Modern and Cinematic: note them before the row is sorted */
		if( trans && trans[0] && GPOINTER_TO_INT( trans[2] ) >= 1000 )
			img_pack_family_note( name );

		/* Add group name to the store */
		gtk_tree_store_append( model, &piter, NULL );
		gtk_tree_store_set( model, &piter, 0, NULL, 1, name, 3, 0, -1 );
		img->plugin_list = g_slist_append(img->plugin_list, module);
		
		/* Add transitions */
		for( bak = trans; *trans; trans += 3 )
		{
			gchar            **d;
			GdkPixbuf          *pixbuf;
			GdkPixbufAnimation *anim;
			GError             *load_error = NULL;
			gint                id = GPOINTER_TO_INT( trans[2] );

			pixbuf = NULL;
			anim = NULL;
			load_error = NULL;
			for( d = pixmap_dirs; *d && ! pixbuf; d++ )
			{
				gchar  *p = g_strdup_printf( "%s%sphoteko-%d.png",
											 *d, G_DIR_SEPARATOR_S, id );
				GError *e = NULL;

				pixbuf = gdk_pixbuf_new_from_file( p, &e );
				if( pixbuf )
				{
					gchar *g = g_strdup_printf( "%s%sphoteko-%d.gif",
												*d, G_DIR_SEPARATOR_S, id );

					anim = gdk_pixbuf_animation_new_from_file( g, NULL );
					g_free( g );
				}
				else if( ! load_error )
					load_error = e;
				else
					g_clear_error( &e );
				g_free( p );
			}

			/* Don't stay silent when the icons can't be loaded (missing
			 * files, or an image loader problem): report it once. */
			if( ! pixbuf && ! icon_error_reported )
			{
				img_message( img, TRUE,
							 _("Can't load the transition icons: %s\n"),
							 load_error ? load_error->message : _("file not found") );
				icon_error_reported = TRUE;
			}
			g_clear_error( &load_error );
			g_module_symbol( module, trans[1], &address );
			gtk_tree_store_append( model, &citer, &piter );
			/* Without an icon the entry would be blank: show its name */
			gtk_tree_store_set( model, &citer, 0, pixbuf,
											   1, pixbuf ? "" : trans[0],
											   2, address,
											   3, id,
											   4, anim,
											   6, trans[0],
											   -1 );
			img->nr_transitions_loaded++;
			if( pixbuf )
				g_object_unref( G_OBJECT( pixbuf ) );
			if( anim )
				g_object_unref( G_OBJECT( anim ) );
		}
		g_free( bak );
	*icon_errp = icon_error_reported;
	return( TRUE );
}

static gchar **
img_plugin_dirs( void )
{
	return( img_search_dirs( PACKAGE_LIB_DIR "/photeko", "lib/photeko",
							 "lib/photeko", "plugins", "./transitions",
							 "transitions/.libs" ) );
}

static gchar **
img_pixmap_dirs( void )
{
	return( img_search_dirs( DATADIR "/photeko/pixmaps", "share/photeko/pixmaps",
							 "share/photeko/pixmaps", "pixmaps", "./pixmaps",
							 "pixmaps" ) );
}

/* Loads one more plugin while Photeko runs (effect packs) */
gboolean
img_load_plugin_file( img_window_struct *img, const gchar *path, gchar **error )
{
	GtkTreeStore *model = GTK_TREE_STORE( gtk_combo_box_get_model( GTK_COMBO_BOX( img->transition_type ) ) );
	GModule      *module = g_module_open( path, G_MODULE_BIND_LOCAL );
	gchar       **pixmap_dirs;
	gboolean      icon_err = TRUE, ok;
	gpointer      sym;

	if( ! module )
	{
		if( error )
			*error = g_strdup( g_module_error() );
		return( FALSE );
	}
	if( img_plugin_is_loaded( img, module ) || ! g_module_symbol( module, "img_get_plugin_info", &sym ) )
	{
		if( error )
			*error = g_strdup( _("the plugin is already loaded or is not a Photeko plugin") );
		return( FALSE );
	}
	pixmap_dirs = img_pixmap_dirs();
	ok = img_register_plugin( img, model, module, pixmap_dirs, &icon_err );
	g_strfreev( pixmap_dirs );
	if( ! ok && error )
		*error = g_strdup( _("a family with the same name is already loaded; restart Photeko") );
	return( ok );
}

void img_load_available_transitions(img_window_struct *img)
{
	GtkTreeIter    piter;
	GtkTreeStore  *model;
	gchar        **search_paths,
				 **path,
				 **pixmap_dirs;
	gboolean       icon_error_reported = FALSE;

	model = GTK_TREE_STORE( gtk_combo_box_get_model(
								GTK_COMBO_BOX( img->transition_type ) ) );
	
	/* Fill the combo box with no transition */
	gtk_tree_store_append( model, &piter, NULL );
	gtk_tree_store_set( model, &piter, 0, NULL,
									   1, _("None"),
									   2, NULL,
									   3, -1,
									   4, NULL,
									   -1);
	gtk_combo_box_set_active( GTK_COMBO_BOX( img->transition_type ), 0 );

	/* Create NULL terminated array of paths that we'll be looking at */
	search_paths = img_plugin_dirs();
	pixmap_dirs = img_pixmap_dirs();

	/* Search all paths listed in array */
	for( path = search_paths; *path; path++ )
	{
		GDir *dir;

		dir = g_dir_open( *path, 0, NULL );
		if( dir == NULL )
			continue;
		img_message( img, FALSE, _("Looking for transitions in: %s\n"), *path );
		
		/* Read the names first so the order is always the same: the modern
		 * transitions come first, the classic ones follow alphabetically. */
		GList *names = NULL, *nl;
		{
			const gchar *n;
			while( ( n = g_dir_read_name( dir ) ) != NULL )
				names = g_list_prepend( names, g_strdup( n ) );
			names = g_list_sort( names, img_plugin_name_cmp );
		}

		for( nl = names; ; nl = nl->next )
		{
			const gchar  *transition_name;
			gchar        *fname = NULL;
			GModule      *module;
			void (*plugin_set_name)(gchar **, gchar ***);

			if ( nl == NULL )
				break;
			transition_name = nl->data;

			/* Only the real plugins: GLib resolves the libtool .la files that sit
			 * next to them to the very same library, which made every transition
			 * show up twice. */
			if( ! g_str_has_suffix( transition_name, "." G_MODULE_SUFFIX ) )
				continue;

			fname = g_build_filename( *path, transition_name, NULL );
			module = g_module_open( fname, G_MODULE_BIND_LOCAL );

			/* Tell why a plugin could not be loaded */
			if( ! module )
				img_message( img, TRUE, _("Can't load plugin %s: %s\n"),
							 fname, g_module_error() );

			if( module && img_plugin_is_loaded(img, module) == FALSE )
				img_register_plugin( img, model, module, pixmap_dirs, &icon_error_reported );
			g_free( fname );
		}
		g_list_free_full( names, g_free );
		g_dir_close( dir );
	}

	if( img->nr_transitions_loaded == 0 )
	{
		gchar *list = g_strjoinv( "\n  ", search_paths );

		img_message( img, TRUE,
					 _("No transitions were found. Folders searched:\n  %s\n"
					   "Did you run 'sudo make install'?\n"), list );
		g_free( list );
	}
	g_strfreev( search_paths );
	g_strfreev( pixmap_dirs );
}

static gboolean img_plugin_is_loaded(img_window_struct *img, GModule *module)
{
	return (g_slist_find(img->plugin_list,module) != NULL);
}

void img_show_file_chooser(GtkWidget *entry, GtkEntryIconPosition UNUSED(icon_pos),int UNUSED(button),img_window_struct *img)
{
	GtkWidget *file_selector;
	gchar *dest_dir;
	gint response;
    GtkFileFilter *video_filter, *all_files_filter;
    gchar *file_extention, *dot_position, *proposed_filename, *file_basename, *stripped_filename;
    gint i;

	file_selector = gtk_file_chooser_dialog_new (_("Please choose the slideshow project filename"),
							GTK_WINDOW (img->photeko_window),
							GTK_FILE_CHOOSER_ACTION_SAVE,
							"_Cancel",
							GTK_RESPONSE_CANCEL,
							"_Save",
							GTK_RESPONSE_ACCEPT,
							NULL);

    /* only video files filter */
    video_filter = gtk_file_filter_new ();

    gtk_file_filter_set_name (video_filter,
                video_format_list[img->video_format_index].name);

    i = 0;
    while (video_format_list[img->video_format_index].file_extensions[i] != NULL)
    {
        file_extention = g_strconcat("*",
                video_format_list[img->video_format_index].file_extensions[i],
                                     NULL);
        gtk_file_filter_add_pattern (video_filter, file_extention);
        g_free(file_extention);
        i++;
    }
    file_extention = video_format_list[img->video_format_index].file_extensions[0];

    gtk_file_chooser_add_filter (GTK_FILE_CHOOSER (file_selector), video_filter);

    /* All files filter */
    all_files_filter = gtk_file_filter_new ();
    gtk_file_filter_set_name(all_files_filter, _("All files"));
    gtk_file_filter_add_pattern(all_files_filter, "*");
    gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(file_selector), all_files_filter);
    
    /* Propose a file name */
    if (img->project_filename)
    {
        file_basename = g_path_get_basename(img->project_filename);
        dot_position = g_strrstr(file_basename, ".");
        if (NULL != dot_position)
        {
            stripped_filename = g_strndup(file_basename, dot_position - file_basename);
            g_free(file_basename);
        }
        else
        {
            stripped_filename = file_basename;
        }
        proposed_filename = g_strjoin(NULL, stripped_filename, file_extention, NULL);
        g_free(stripped_filename);
    }
    else
        proposed_filename = g_strjoin(NULL, "unknown", file_extention, NULL);
 
    gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER (file_selector), proposed_filename);
    g_free(proposed_filename);

    /* set current dir to the project current dir */
    if (img->project_current_dir)
		gtk_file_chooser_set_current_folder(GTK_FILE_CHOOSER(file_selector),img->project_current_dir);

	gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER (file_selector),TRUE);
	response = gtk_dialog_run (GTK_DIALOG(file_selector));
	if (response == GTK_RESPONSE_ACCEPT)
	{
		dest_dir = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER (file_selector));
		gtk_entry_set_text(GTK_ENTRY(entry),dest_dir);
		g_free(dest_dir);
	}
	gtk_widget_destroy(file_selector);
}

slide_struct *
img_create_new_slide( void )
{
	slide_struct    *slide = NULL;

	slide = g_slice_new0( slide_struct );
	if( slide )
	{
		/* Still part */
		slide->duration = 1.0;

		/* Transition */
		slide->path = g_strdup( "0" );
		slide->transition_id = -1;
		slide->speed = NORMAL;

		/* Ken Burns */
		slide->cur_point = -1;

		/* Subtitles */
		slide->anim_duration = 1;
		slide->posX = 0;
		slide->posY = 1;
		slide->font_desc = pango_font_description_from_string( "Sans 12" );
		slide->font_color[0] = 0; /* R */
		slide->font_color[1] = 0; /* G */
		slide->font_color[2] = 0; /* B */
		slide->font_color[3] = 1; /* A */
		/* default: no font color border */
        slide->font_brdr_color[0] = 1; /* R */
        slide->font_brdr_color[1] = 1; /* G */
        slide->font_brdr_color[2] = 1; /* B */
        slide->font_brdr_color[3] = 1; /* A */
        /* default: no font background color */
        slide->font_bg_color[0] = 1; /* R */
        slide->font_bg_color[1] = 1; /* G */
        slide->font_bg_color[2] = 1; /* B */
        slide->font_bg_color[3] = 0; /* A */
        /* default: no font border color */
        slide->border_color[0] = 1; /* R */
        slide->border_color[1] = 1; /* G */
        slide->border_color[2] = 1; /* B */

		slide->border_width = 1;

		slide->video_vol = 1.0;
		slide->video_music = 0.2;
		slide->video_keep_audio = TRUE;

        /* Load error handling */
        slide->load_ok = TRUE;
        slide->original_filename = NULL;
	}

	return( slide );
}

void
img_set_slide_file_info( slide_struct *slide,
						 const gchar  *filename )
{
	GdkPixbufFormat *format;
	gint             width,
					 height;

	format = gdk_pixbuf_get_file_info( filename, &width, &height );

	slide->o_filename = g_strdup( filename );
	slide->p_filename = g_strdup( filename );
	slide->angle = 0;

	slide->resolution = g_strdup_printf( "%d x %d", width, height );
	slide->type = format ? gdk_pixbuf_format_get_name( format ) : NULL;
}

void
img_set_slide_gradient_info( slide_struct *slide,
							 gint          gradient,
							 gdouble      *start_color,
							 gdouble      *stop_color,
							 gdouble      *start_point,
							 gdouble      *stop_point )
{
	gint i;

	slide->gradient = gradient;
	for( i = 0; i < 3; i++ )
	{
		slide->g_start_color[i] = start_color[i];
		slide->g_stop_color[i]  = stop_color[i];
	}
	for( i = 0; i < 2; i++ )
	{
		slide->g_start_point[i] = start_point[i];
		slide->g_stop_point[i]  = stop_point[i];
	}
}

GdkPixbuf *img_set_fade_gradient(img_window_struct *img, gint gradient, slide_struct *slide_info)
{
	GdkPixbuf		*pix = NULL;
	GtkTreeIter 	iter;
	GtkTreeModel 	*model;
	gpointer     	address;

	if (gradient == 3)
	{
		model = gtk_combo_box_get_model( GTK_COMBO_BOX( img->transition_type ) );
		/* 10:0 is the path string pointing to the Cross Fade transition */
		gtk_tree_model_get_iter_from_string( model, &iter, "10:0" );
		gtk_tree_model_get( model, &iter, 0, &pix,
										  2, &address,
										 -1 );
		slide_info->transition_id = 19;
		slide_info->render = address;
		if (slide_info->path)
		{
			g_free(slide_info->path);
			slide_info->path = g_strdup("10:0");
		}
	}
	else
	{
		if (slide_info->path)
		{
			g_free(slide_info->path);
			slide_info->path = g_strdup("0");
		}
		slide_info->transition_id = -1;
		slide_info->render = NULL;
	}
	return pix;
}

void
img_set_slide_still_info( slide_struct      *slide,
						  gdouble           duration,
						  img_window_struct *img )
{
	if( slide->duration != duration )
	{
		slide->duration = duration;

		if( ! img->total_dur_id )
			img->total_dur_id =
				g_idle_add( (GSourceFunc)img_set_total_slideshow_duration, img );
	}
}

void
img_set_slide_transition_info( slide_struct      *slide,
							   GtkListStore      *store,
							   GtkTreeIter       *iter,
							   GdkPixbuf         *pix,
							   const gchar       *path,
							   gint               transition_id,
							   ImgRender          render,
							   gdouble            speed,
							   img_window_struct *img )
{
	/* Set transition render. */
	if( path && ( slide->transition_id != transition_id ) )
	{
		if( slide->path )
			g_free( slide->path );

		slide->path = g_strdup( path );
		slide->transition_id = transition_id;
		slide->render = render;

		gtk_list_store_set( store, iter, 2, pix, -1 );
	}

	if( speed > 0 && ( slide->speed != speed ) )
	{
		slide->speed = speed;

		if( ! img->total_dur_id )
			img->total_dur_id =
				g_idle_add( (GSourceFunc)img_set_total_slideshow_duration, img );
	}
}

void
img_set_slide_ken_burns_info( slide_struct *slide,
							  gint          cur_point,
							  gsize         length,
							  gdouble      *points )
{
	ImgStopPoint *point;
	gsize          i,
				  full;

	if( slide->no_points )
	{
		g_list_free( slide->points );
		slide->no_points = 0;
	}

	for( i = 0; i < length; i += 4 )
	{
		/* Create new point */
		point = g_slice_new( ImgStopPoint );
		point->time = (gint)( points[0 + i] + 0.5 );
		point->offx = points[1 + i];
		point->offy = points[2 + i];
		point->zoom = points[3 + i];
		
		/* Append it to the list */
		slide->points = g_list_append( slide->points, point );
		slide->no_points++;
	}

	slide->cur_point = CLAMP( cur_point, -1, slide->no_points - 1 );

	full = img_calc_slide_duration_points( slide->points,
										   slide->no_points );
	if( full )
		slide->duration = full;
}

void
img_free_slide_struct( slide_struct *entry )
{
	GList *tmp;

	/* the lower third layer of a clip goes with it */
	img_layers_forget_slide( entry );
	img_slide_set_p_filename(entry, NULL);

	g_free(entry->o_filename);
	g_free(entry->resolution);
	if (entry->type) g_free(entry->type);
	
	if (entry->subtitle)
		g_free(entry->subtitle);
	if (entry->pattern_filename)
		g_free(entry->pattern_filename);
	g_free( entry->tpl_headline );
	g_free( entry->blur_src );
	g_free( entry->video_path );
	g_free( entry->video_lower1 );
	g_free( entry->video_lower2 );
	g_free( entry->video_mark );
	g_free( entry->tpl_caption );
	g_free( entry->tpl_brand );
	g_free( entry->tpl_credit );
	g_free( entry->tpl_font );
	
	/* Free stop point list */
	for( tmp = entry->points; tmp; tmp = g_list_next( tmp ) )
		g_slice_free( ImgStopPoint, tmp->data );
	g_list_free( entry->points );

	g_slice_free( slide_struct, entry );
}

gboolean
img_set_total_slideshow_duration( img_window_struct *img )
{
	gchar        *time;
	GtkTreeIter   iter;
	slide_struct *entry;
	GtkTreeModel *model;

	img->total_secs = 0;

	model = GTK_TREE_MODEL( img->thumbnail_model );
	if( gtk_tree_model_get_iter_first( model, &iter ) )
	{
		do
		{
			gtk_tree_model_get( model, &iter, 1, &entry, -1 );
			img->total_secs += entry->duration;
			
			if(entry->render)
				img->total_secs += entry->speed;
		}
		while( gtk_tree_model_iter_next( model, &iter ) );

		/* Add time of last pseudo slide */
		if( img->final_transition.render && img->bye_bye_transition)
			img->total_secs += img->final_transition.speed;
	}
	img->total_secs = ceil(img->total_secs);
	time = img_convert_seconds_to_time((gint)img->total_secs);
	gtk_label_set_text(GTK_LABEL (img->total_time_data),time);
	g_free(time);

	img_timeline_refresh();
	/* This is here only to be able to add this to idle source. */
	img->total_dur_id = 0;
	return( FALSE );
}

gint
img_calc_slide_duration_points( GList *list,
								gint   length )
{
	GList        *tmp;
	gint          i, duration = 0;
	ImgStopPoint *point;

	/* If we have no points, return 0 */
	if( length == 0 )
		return( 0 );

	/* Calculate length */
	for( tmp = list, i = 0; i < length; tmp = g_list_next( tmp ), i++ )
	{
		point = (ImgStopPoint *)tmp->data;
		duration += point->time;
	}

	return( duration );
}

/*
 * img_scale_image:
 *
 * This function should be called for all image loading needs. It'll properly
 * scale and trim loaded images, add borders if needed and return surface or
 * pixbuf of requested size.
 *
 * If one of the size requests is 0, the other one will be calculated from
 * first one with aspect ratio calculation. If both dimensions are 0, image
 * will be loaded from disk at original size (this is mainly used for export,
 * when we want to have images at their best quality).
 *
 * Return value: TRUE if image loading succeded, FALSE otherwise.
 */
/* Blurred backdrop: when a photo does not fill the video frame, the empty
 * area is filled with a blurred, enlarged copy of the photo (the look used
 * by the social networks) instead of plain bars. */
static gboolean img_blur_background = FALSE;

void
img_set_blur_background( gboolean blur )
{
	img_blur_background = blur;
}

static GdkPixbuf *
img_make_blur_backdrop( GdkPixbuf *src, gint width, gint height )
{
	gint       sw = gdk_pixbuf_get_width( src );
	gint       sh = gdk_pixbuf_get_height( src );
	gdouble    scale = MAX( (gdouble)width / sw, (gdouble)height / sh );
	gint       cw = MIN( sw, (gint)( width / scale + 0.5 ) );
	gint       ch = MIN( sh, (gint)( height / scale + 0.5 ) );
	GdkPixbuf *crop, *small, *big, *dark;
	gint       bw = MAX( 2, width / 24 ), bh = MAX( 2, height / 24 );

	if( cw < 1 ) cw = 1;
	if( ch < 1 ) ch = 1;

	/* Cover-crop the centre of the photo, shrink it a lot and enlarge it
	 * again with a smooth filter: cheap, strong blur. */
	crop = gdk_pixbuf_new_subpixbuf( src, ( sw - cw ) / 2, ( sh - ch ) / 2,
									 cw, ch );
	small = gdk_pixbuf_scale_simple( crop, bw, bh, GDK_INTERP_HYPER );
	g_object_unref( crop );
	big = gdk_pixbuf_scale_simple( small, width, height, GDK_INTERP_BILINEAR );
	g_object_unref( small );

	/* Slightly darken, so the photo in front stands out */
	dark = gdk_pixbuf_new( GDK_COLORSPACE_RGB, FALSE, 8, width, height );
	gdk_pixbuf_fill( dark, 0x000000ff );
	gdk_pixbuf_composite( big, dark, 0, 0, width, height, 0, 0, 1, 1,
						  GDK_INTERP_NEAREST, 215 );
	g_object_unref( big );

	return( dark );
}

gboolean
img_scale_image( const gchar      *filename,
				 gdouble           ratio,
				 gint              width,
				 gint              height,
				 gboolean          distort,
				 gdouble          *color,
				 GdkPixbuf       **pixbuf,
				 cairo_surface_t **surface )
{
	GdkPixbuf *loader;             /* Pixbuf used for loading */
	gint       i_width, i_height;  /* Image dimensions */
	gint       offset_x, offset_y; /* Offset values for borders */
	gdouble    i_ratio;            /* Export and image aspect ratios */
	gdouble    skew;               /* Transformation between ratio and
											 i_ratio */
	GError     *error = NULL;
	gboolean   transform = FALSE;  /* Flag that controls scalling */

	/* MAximal distortion values */
	gdouble max_stretch = 0.1280;
	gdouble max_crop    = 0.8500;

	/* Borderline skew values */
	gdouble max_skew = ( 1 + max_stretch ) / max_crop;
	gdouble min_skew = ( 1 - max_stretch ) * max_crop;

	/* Obtain information about image being loaded */
	if (!filename) {
	    return FALSE;
	}
	if (!gdk_pixbuf_get_file_info( filename, &i_width, &i_height )) {
	    g_message("Cannot load image info from %s", filename);
	    return FALSE;
	}

	/* How distorted images would be if we scaled them */
	i_ratio = (gdouble)i_width / i_height;
	skew = ratio / i_ratio;

	/* Calculationg surface dimensions.
	 *
	 * In order to be as flexible as possible, this function can load images at
	 * various sizes, but at aspect ration that matches the aspect ratio of main
	 * preview area. How size is determined? If width argument is not -1, this
	 * is taken as a reference dimension from which height is calculated (if
	 * height argument also present, it's ignored). If width argument is -1,
	 * height is taken as a reference dimension. If both width and height are
	 * -1, surface dimensions are calculated to to fit original image.
	 */
	if( width > 0 )
	{
		/* Calculate height according to width */
		height = width / ratio;
	}
	else if( height > 0 )
	{
		/* Calculate width from height */
		width = height * ratio;
	}
	else
	{
		/* Load image at maximum quality
		 *
		 * If the user doesn't want to have distorted images, we create slightly
		 * bigger surface that will hold borders too.
		 *
		 * If images should be distorted, we first check if we're able to fit
		 * image without distorting it too much. If images would be largely
		 * distorted, we simply load them undistorted.
		 *
		 * If we came all the way to  here, then we're able to distort image.
		 */
		if( ( ! distort )       || /* Don't distort */
			( skew > max_skew ) || /* Image is too wide */
			( skew < min_skew )  ) /* Image is too tall */
		{
			/* User doesn't want images to be distorted or distortion would be
			 * too intrusive. */
			if( ratio < i_ratio )
			{
				/* Borders will be added on left and right */
				width = i_width;
				height = width / ratio;
			}
			else
			{
				/* Borders will be added on top and bottom */
				height = i_height;
				width = height * ratio;
			}
		}
		else
		{
			/* User wants images to be distorted and we're able to do it
			 * without ruining images. */
			if( ratio < i_ratio )
			{
				/* Image will be distorted horizontally */
				height = i_height;
				width = height * ratio;
			}
			else
			{
				/* Image will be distorted vertically */
				width = i_width;
				height = width / ratio;
			}
		}
	}

	/* Will image be disotrted?
	 *
	 * Conditions:
	 *  - user allows us to do it
	 *  - skew is in sensible range
	 *  - image is not smaller than exported wideo size
	 */
	transform = distort && skew < max_skew && skew > min_skew &&
				( i_width >= width || i_height >= height );

	/* Load image into pixbuf at proper size */
	if( transform )
	{
		gint lw, lh;

		/* Images will be loaded at slightly modified dimensions */
		if( ratio < i_ratio )
		{
			/* Horizontal scaling */
			lw = (gdouble)width / ( skew + 1 ) * 2;
			lh = height;
		}
		else
		{
			/* Vertical scaling */
			lw = width;
			lh = (gdouble)height * ( skew + 1 ) / 2;
		}
		loader = gdk_pixbuf_new_from_file_at_scale( filename, lw, lh, FALSE, &error );
	}
	else
	{
		/* Simply load image into pixbuf at size */
		loader = gdk_pixbuf_new_from_file_at_size( filename, width, height, &error );
	}
	if( ! loader ) {
		g_message( "While loading image data from %s: %s.", filename, error->message );
		g_error_free( error );
		return( FALSE );
	}

	i_width  = gdk_pixbuf_get_width( loader );
	i_height = gdk_pixbuf_get_height( loader );

	/* Calculate offsets */
	offset_x = ( width - i_width ) / 2;   /* CAN BE NEGATIVE!!! */
	offset_y = ( height - i_height ) / 2; /* CAN BE NEGATIVE!!! */

	/* Prepare output
	 *
	 * We can give two different output formats: cairo_surface_t and GdkPixbuf.
	 */
	if( pixbuf )
	{
		/* Create new pixbuf with loaded image */
		GdkPixbuf *tmp_pix;   /* Pixbuf used for loading */
		guint32    tmp_color; /* Background color */

		tmp_color = ( (gint)( color[0] * 0xff ) << 24 ) |
					( (gint)( color[1] * 0xff ) << 16 ) |
					( (gint)( color[2] * 0xff ) <<  8 );
		if( img_blur_background && ! transform &&
			( offset_x > 0 || offset_y > 0 ) )
			tmp_pix = img_make_blur_backdrop( loader, width, height );
		else
		{
			tmp_pix = gdk_pixbuf_new( GDK_COLORSPACE_RGB, FALSE, 8, width, height );
			gdk_pixbuf_fill( tmp_pix, tmp_color );
		}
		gdk_pixbuf_composite( loader, tmp_pix,
							  MAX( 0, offset_x ), MAX( 0, offset_y ),
							  MIN( i_width, width ), MIN( i_height, height ),
							  offset_x, offset_y, 1, 1,
							  GDK_INTERP_BILINEAR, 255 );

		*pixbuf = tmp_pix;
	}
	if( surface )
	{
		/* Paint surface with loaded image
		 * 
		 * If image cannot be scalled, transform is FALSE. In this case, just
		 * borders are added. If transform is not 0, than scale image before
		 * painting it. */
		cairo_t         *cr;       /* Cairo, used to transform image */
		cairo_surface_t *tmp_surf; /* Surface to draw on */

		/* Create image surface with proper dimensions */
		tmp_surf = cairo_image_surface_create( CAIRO_FORMAT_RGB24,
											   width, height );

		cr = cairo_create( tmp_surf );
		
		if( ! transform )
		{
			if( img_blur_background && ( offset_x > 0 || offset_y > 0 ) )
			{
				GdkPixbuf *bd = img_make_blur_backdrop( loader, width, height );
				gdk_cairo_set_source_pixbuf( cr, bd, 0, 0 );
				cairo_paint( cr );
				g_object_unref( bd );
			}
			else
			{
				/* Fill with background color */
				cairo_set_source_rgb( cr, color[0], color[1], color[2] );
				cairo_paint( cr );
			}
		}
		
		/* Paint image */
		gdk_cairo_set_source_pixbuf( cr, loader, offset_x, offset_y );
		cairo_paint( cr );
		
		cairo_destroy( cr );

		/* Return surface */
		*surface = tmp_surf;
		/* Video clip posters are recomposed according to their model */
		img_video_post_scale( filename, tmp_surf, color );
	}

	/* Free temporary pixbuf */
	g_object_unref( G_OBJECT( loader ) );

	return( TRUE );
}

void
img_sync_timings( slide_struct      *slide,
				  img_window_struct *img )
{
	/* If times are already synchronized, return */
	if( slide->duration >= slide->anim_duration )
		return;

	/* Do the right thing;) */
	if( slide->no_points )
	{
		gint          diff;
		ImgStopPoint *point;

		/* Calculate difference that we need to accomodate */
		diff = slide->anim_duration - slide->duration;

		/* Elongate last point */
		point = (ImgStopPoint *)g_list_last( slide->points )->data;
		point->time += diff;
		
		/* Update Ken Burns display */
		gtk_spin_button_set_value( GTK_SPIN_BUTTON( img->ken_duration ),
								   point->time );
	}
}

void img_select_nth_slide(img_window_struct *img, gint slide_to_select)
{
	GtkTreePath *path;

	gtk_icon_view_unselect_all(GTK_ICON_VIEW (img->active_icon));
	path = gtk_tree_path_new_from_indices(slide_to_select, -1);
	gtk_icon_view_set_cursor (GTK_ICON_VIEW (img->active_icon), path, NULL, FALSE);
	gtk_icon_view_select_path (GTK_ICON_VIEW (img->active_icon), path);
	gtk_icon_view_scroll_to_path (GTK_ICON_VIEW (img->active_icon), path, FALSE, 0, 0);
	gtk_tree_path_free (path);
}

GdkPixbuf *
img_convert_surface_to_pixbuf( cairo_surface_t *surface )
{
	GdkPixbuf *pixbuf;
	gint       w, h, ss, sp, row, col;
	guchar    *data_s, *data_p;

	/* Information about surface */
	w = cairo_image_surface_get_width( surface );
	h = cairo_image_surface_get_height( surface );
	ss = cairo_image_surface_get_stride( surface );
	data_s = cairo_image_surface_get_data( surface );

	/* Create new pixbuf according to upper specs */
	pixbuf = gdk_pixbuf_new( GDK_COLORSPACE_RGB, FALSE, 8, w, h );

	/* Get info about new pixbuf */
	sp = gdk_pixbuf_get_rowstride( pixbuf );
	data_p = gdk_pixbuf_get_pixels( pixbuf );

	/* Copy pixels */
	for( row = 0; row < h; row++ )
	{
		for( col = 0; col < w; col++ )
		{
			gint index_s, index_p;

			index_s = row * ss + col * 4;
			index_p = row * sp + col * 3;

			data_p[index_p + 0] = data_s[index_s + 2];
			data_p[index_p + 1] = data_s[index_s + 1];
			data_p[index_p + 2] = data_s[index_s + 0];
		}
	}

	return( pixbuf );
}

gboolean
img_scale_gradient( gint              gradient,
					gdouble          *p_start,
					gdouble          *p_stop,
					gdouble          *c_start,
					gdouble          *c_stop,
					gint              width,
					gint              height,
					GdkPixbuf       **pixbuf,
					cairo_surface_t **surface )
{
	cairo_surface_t *sf;
	cairo_t         *cr;
	cairo_pattern_t *pat;
	gdouble          diffx, diffy, radius;

	sf = cairo_image_surface_create( CAIRO_FORMAT_RGB24, width, height );
	cr = cairo_create( sf );

	switch( gradient )
	{
		case 0: case 3: /* Solid and gradient fade */
			cairo_set_source_rgb( cr, c_start[0], c_start[1], c_start[2] );
			cairo_paint( cr );
			break;

		case 1: /* Linear gradient */
			pat = cairo_pattern_create_linear( p_start[0] * width,
											   p_start[1] * height,
											   p_stop[0] * width,
											   p_stop[1] * height );
			cairo_pattern_add_color_stop_rgb( pat, 0, c_start[0],
											  c_start[1], c_start[2] );
			cairo_pattern_add_color_stop_rgb( pat, 1, c_stop[0],
											  c_stop[1], c_stop[2] );
			cairo_set_source( cr, pat );
			cairo_paint( cr );
			cairo_pattern_destroy( pat );
			break;

		case 2: /* Radial gradient */
			diffx = ABS( p_start[0] - p_stop[0] ) * width;
			diffy = ABS( p_start[1] - p_stop[1] ) * height;
			radius = sqrt( pow( diffx, 2 ) + pow( diffy, 2 ) );

			pat = cairo_pattern_create_radial( p_start[0] * width,
											   p_start[1] * height, 0,
											   p_start[0] * width,
											   p_start[1] * height, radius );
			cairo_pattern_add_color_stop_rgb( pat, 0, c_start[0],
											  c_start[1], c_start[2] );
			cairo_pattern_add_color_stop_rgb( pat, 1, c_stop[0],
											  c_stop[1], c_stop[2] );
			cairo_set_source( cr, pat );
			cairo_paint( cr );
			cairo_pattern_destroy( pat );
			break;
	}
	cairo_destroy( cr );

	if( surface )
		*surface = sf;
	else
	{
		*pixbuf = img_convert_surface_to_pixbuf( sf );
		cairo_surface_destroy( sf );
	}

	return( TRUE );
}

/* Prints a message in the message tab */
void
img_message (img_window_struct *img,
             gboolean alert_user,
             gchar *message, ...)
{
        GtkTextIter message_end;
        va_list args;
        char *parsed_message;
        int parsed_message_size = 0;

        va_start (args, message);
        parsed_message_size = vsnprintf(NULL, 0, message, args);
        va_end(args);
        /* if we have a glibc 2.0, just print the first 500 char */
        if (-1 == parsed_message_size)
            parsed_message_size = 500;
        parsed_message = malloc(parsed_message_size + 1);

//        vprintf(message, args);
        va_start(args, message);
        vsnprintf(parsed_message, parsed_message_size + 1, message, args);
        va_end(args);

        gtk_text_buffer_get_end_iter(img->message_buffer, &message_end);
        gtk_text_buffer_insert(img->message_buffer, &message_end,
                               parsed_message, -1);

        printf ("%s",parsed_message);

        free(parsed_message);

        if (alert_user)
        {
            PangoAttrList *   pango_list = pango_attr_list_new();
            PangoAttribute *  pango_attr = pango_attr_weight_new (PANGO_WEIGHT_BOLD);
            pango_attr_list_insert(pango_list, pango_attr);
            gtk_label_set_attributes(GTK_LABEL(img->message_label), pango_list);
            pango_attr_list_unref (pango_list);
        }

}

void
img_check_for_encoder(img_window_struct *img)
{
	/* avconv no longer exists in current distributions: ffmpeg only */
	gchar *name = g_find_program_in_path("ffmpeg");

	if (name == NULL)
	{
		img_message(img, FALSE, "ffmpeg not found! Please install it (sudo apt install ffmpeg).\n");
		img->encoder_name = g_strdup("ffmpeg");
	}
	else
	{
		img_message(img, FALSE, "Using ffmpeg for encoding.\n");
		img->encoder_name = name;
	}
}

void img_delete_subtitle_pattern(GtkButton *button, img_window_struct *img)
{
	slide_struct 	*slide = img->current_slide;
	GdkPixbuf 		*pixbuf;
	GtkWidget		*tmp_image,*fc;
	GtkIconTheme	*icon_theme;

	if (slide->pattern_filename)
	{
		g_free(slide->pattern_filename);
		slide->pattern_filename = NULL;
	}
	icon_theme = gtk_icon_theme_get_default();
	pixbuf = gtk_icon_theme_load_icon(icon_theme,"image", 20, 0, NULL);
	tmp_image = gtk_image_new_from_pixbuf(pixbuf);
	gtk_widget_show(tmp_image);
	if (pixbuf) g_object_unref(pixbuf);
	
	gtk_tool_button_set_icon_widget(GTK_TOOL_BUTTON(img->pattern_image), tmp_image);
	gtk_widget_set_sensitive(img->sub_color, TRUE);
	gtk_widget_set_tooltip_text(img->sub_color, _("Click to choose the font color"));

	fc = gtk_widget_get_toplevel(GTK_WIDGET(button));
	gtk_widget_destroy(fc);
	gtk_widget_queue_draw( img->image_area );
}

/* Command line that plays a sound file. ffplay comes with ffmpeg (always there);
 * sox's "play" is only a fallback, because it needs extra packages for sound output. */
gchar *
img_player_cmdline( const gchar *file, gdouble start )
{
	gchar *q = g_shell_quote( file ), *cmd;
	gchar  tb[G_ASCII_DTOSTR_BUF_SIZE];

	g_ascii_dtostr( tb, sizeof tb, start );
	if( g_find_program_in_path( "ffplay" ) )
	{
		if( start > 0.01 )
			cmd = g_strdup_printf( "ffplay -nodisp -autoexit -loglevel quiet -ss %s %s", tb, q );
		else
			cmd = g_strdup_printf( "ffplay -nodisp -autoexit -loglevel quiet %s", q );
	}
	else if( start > 0.01 )
		cmd = g_strdup_printf( "play -t %s %s trim %s", img_get_audio_filetype( file ), q, tb );
	else
		cmd = g_strdup_printf( "play -t %s %s", img_get_audio_filetype( file ), q );
	g_free( q );
	return( cmd );
}

/* ---- sound jobs of the preview ------------------------------------------------
 * The preview mixes the music and the sound of the clips with ffmpeg. Each
 * ffmpeg run goes through img_audio_job(): its result is kept (with a key made
 * of the command and of the files it reads), so an unchanged mix is reused at
 * once; and while the preview is being started the runs are only queued and
 * then done in a thread, so the window never freezes. */

typedef struct { gchar **argv; gchar *out; gchar *key; } AJob;

static GPtrArray  *aj_queue = NULL;
static gboolean    aj_defer = FALSE;
static GHashTable *aj_keys = NULL;       /* output file -> key, this session */
static gchar     **aj_player = NULL;     /* player to start when the jobs are done */

typedef struct { GPtrArray *q; gboolean ok; GSourceFunc done; gpointer data; } AJRun;
static gboolean    aj_last_ok = TRUE;   /* result of the last runs in the thread */
static gboolean    aj_busy = FALSE;
static AJRun      *aj_pending = NULL;

static gchar *
aj_key( gchar **argv, const gchar *out )
{
	GChecksum *c = g_checksum_new( G_CHECKSUM_SHA1 );
	gchar     *r;
	gint       i;

	for( i = 0; argv[i]; i++ )
	{
		const gchar *k;
		GStatBuf     st;

		g_checksum_update( c, (const guchar *)argv[i], -1 );
		g_checksum_update( c, (const guchar *)"\x1f", 1 );
		if( ! g_strcmp0( argv[i], out ) )
			continue;
		k = aj_keys ? g_hash_table_lookup( aj_keys, argv[i] ) : NULL;
		if( k )
			g_checksum_update( c, (const guchar *)k, -1 );
		else if( g_stat( argv[i], &st ) == 0 && S_ISREG( st.st_mode ) )
		{
			gchar b[80];
			g_snprintf( b, sizeof b, "%" G_GINT64_FORMAT ":%" G_GINT64_FORMAT, (gint64)st.st_size, (gint64)st.st_mtime );
			g_checksum_update( c, (const guchar *)b, -1 );
		}
	}
	r = g_strdup( g_checksum_get_string( c ) );
	g_checksum_free( c );
	return( r );
}

static gboolean
aj_spawn( gchar **argv, gchar **err_line )
{
	gint     status = 0;
	GError  *err = NULL;
	gchar   *se = NULL;
	gboolean ok = g_spawn_sync( NULL, argv, NULL, G_SPAWN_SEARCH_PATH | G_SPAWN_STDOUT_TO_DEV_NULL,
								NULL, NULL, NULL, &se, &status, &err );

	if( err_line )
	{
		if( err )
			*err_line = g_strdup( err->message );
		else if( se && *se )
		{
			gchar **l = g_strsplit( g_strstrip( se ), "\n", -1 );
			guint   n = g_strv_length( l );
			*err_line = g_strdup( n ? l[n - 1] : "" );
			g_strfreev( l );
		}
	}
	if( err )
		g_error_free( err );
	g_free( se );
	return( ok && status == 0 );
}

static void
aj_store_key( const gchar *out, const gchar *key, gboolean ok )
{
	gchar *kf = g_strconcat( out, ".key", NULL );

	if( ok )
		g_file_set_contents( kf, key, -1, NULL );
	else
		g_unlink( kf );
	g_free( kf );
}

/* Runs ffmpeg (@argv) that writes @out, or reuses @out when nothing changed.
 * While the preview starts, only queues the run and returns TRUE. */
gboolean
img_audio_job( gchar **argv, const gchar *out, gchar **err_line )
{
	gchar   *key = aj_key( argv, out ), *kf, *old = NULL;
	gboolean ok;

	if( ! aj_keys )
		aj_keys = g_hash_table_new_full( g_str_hash, g_str_equal, g_free, g_free );
	g_hash_table_replace( aj_keys, g_strdup( out ), g_strdup( key ) );
	kf = g_strconcat( out, ".key", NULL );
	if( g_file_test( out, G_FILE_TEST_EXISTS ) && g_file_get_contents( kf, &old, NULL, NULL ) && ! g_strcmp0( old, key ) )
	{
		g_free( old ); g_free( kf ); g_free( key );
		return( TRUE );       /* same mix as last time */
	}
	g_free( old );
	g_free( kf );
	if( aj_defer )
	{
		AJob *j = g_new0( AJob, 1 );

		j->argv = g_strdupv( argv );
		j->out = g_strdup( out );
		j->key = key;
		g_ptr_array_add( aj_queue, j );
		return( TRUE );
	}
	ok = aj_spawn( argv, err_line );
	aj_store_key( out, key, ok );
	g_free( key );
	return( ok );
}

/* TRUE while the runs are only being queued (the result files may not exist yet) */
gboolean
img_audio_jobs_deferring( void )
{
	return( aj_defer );
}

void
img_audio_jobs_begin( void )
{
	if( ! aj_queue )
		aj_queue = g_ptr_array_new();
	aj_defer = TRUE;
	g_strfreev( aj_player );
	aj_player = NULL;
}

static gpointer aj_thread( gpointer d );

static gboolean
aj_done_idle( gpointer d )
{
	AJRun *r = d;
	guint  i;

	for( i = 0; i < r->q->len; i++ )
	{
		AJob *j = g_ptr_array_index( r->q, i );
		g_strfreev( j->argv ); g_free( j->out ); g_free( j->key ); g_free( j );
	}
	g_ptr_array_free( r->q, TRUE );
	aj_last_ok = r->ok;
	aj_busy = FALSE;
	if( aj_pending )
	{
		AJRun *n = aj_pending;
		aj_pending = NULL;
		aj_busy = TRUE;
		g_thread_unref( g_thread_new( "photeko-sound", aj_thread, n ) );
	}
	if( r->done )
		r->done( r->data );
	g_free( r );
	return( G_SOURCE_REMOVE );
}

static gpointer
aj_thread( gpointer d )
{
	AJRun *r = d;
	guint  i;

	r->ok = TRUE;
	for( i = 0; i < r->q->len && r->ok; i++ )
	{
		AJob *j = g_ptr_array_index( r->q, i );
		gboolean ok = aj_spawn( j->argv, NULL ) && g_file_test( j->out, G_FILE_TEST_EXISTS );

		aj_store_key( j->out, j->key, ok );
		r->ok = ok;
	}
	g_idle_add( aj_done_idle, r );
	return( NULL );
}

gboolean
img_audio_jobs_ok( void )
{
	return( aj_last_ok );
}

/* Ends the queueing. If runs were queued, they are done in a thread and
 * @done( @data ) is called in the main loop afterwards (see
 * img_audio_jobs_ok); returns TRUE. Without runs it returns FALSE at once. */
gboolean
img_audio_jobs_end( GSourceFunc done, gpointer data )
{
	AJRun *r;
	GThread *t;

	aj_defer = FALSE;
	if( ! aj_queue || aj_queue->len == 0 )
		return( FALSE );
	r = g_new0( AJRun, 1 );
	r->q = aj_queue;
	aj_queue = g_ptr_array_new();
	r->done = done;
	r->data = data;
	if( aj_busy )
	{
		/* the previous runs still write the same files: these wait for them */
		if( aj_pending )
		{
			guint i;
			for( i = 0; i < aj_pending->q->len; i++ )
				g_ptr_array_add( r->q, g_ptr_array_index( aj_pending->q, i ) );
			g_ptr_array_free( aj_pending->q, TRUE );
			g_free( aj_pending );
		}
		aj_pending = r;
		return( TRUE );
	}
	aj_busy = TRUE;
	t = g_thread_new( "photeko-sound", aj_thread, r );
	g_thread_unref( t );
	(void)t;
	return( TRUE );
}

/* Starts the sound player that was put aside while the sound was prepared */
gboolean
img_audio_jobs_start_player( img_window_struct *img )
{
	gboolean ret;

	if( ! aj_player )
		return( FALSE );
	ret = g_spawn_async_with_pipes( NULL, aj_player, NULL,
									G_SPAWN_SEARCH_PATH | G_SPAWN_DO_NOT_REAP_CHILD |
									G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL,
									child_die_with_parent, NULL, &img->play_child_pid, NULL, NULL, NULL, NULL );
	/* collect it when it ends (paused or finished), or it stays as a zombie */
	if( ret )
		g_child_watch_add( img->play_child_pid, (GChildWatchFunc)player_exited, img );
	g_strfreev( aj_player );
	aj_player = NULL;
	return( ret );
}

void img_preview_with_music(img_window_struct *img, gint offset)
{
	GtkTreeModel *model;
	GtkTreeIter iter;
	gchar	*cmd_line, *path, *filename, *file, *time;
	gchar 	**argv;
	gint argc, selected_slide_number, count = 0;
	gboolean ret, custom_mix = FALSE, have_music;
	gchar   *clips_wav, *duck = NULL;

	model = gtk_tree_view_get_model( GTK_TREE_VIEW( img->music_file_treeview ) );
	have_music = gtk_tree_model_get_iter_first( model, &iter );
	/* The sound of the video clips is part of the preview too */
	clips_wav = img_video_build_audio( img, &duck );
	if( ! have_music && ! clips_wav )
	{
		g_free( duck );
		return;
	}

	if( have_music )
	{
		gtk_tree_model_get(GTK_TREE_MODEL(img->music_file_liststore), &iter, 0, &path, 1, &filename, -1);
		file = g_build_filename(path, filename, NULL);
		g_free(path);
		g_free(filename);
	}
	else
	{
		file = g_strdup( clips_wav );
		custom_mix = TRUE;
	}

	/* Tracks moved or with fades, or clip sound: preview the mixed result */
	if (have_music && (img_music_is_custom(img) || offset > 0 || img->preview_seek > 0 || clips_wav))
	{
		gchar *mix = img_music_build_mix(img, img->total_secs);
		if (mix)
		{
			g_free(file);
			file = mix;
			custom_mix = TRUE;
		}
	}
	if( have_music && clips_wav && custom_mix )
	{
		gchar *out = g_strdup_printf( "%s/photeko_preview_%d.wav", g_get_tmp_dir(), (int)getpid() );
		gchar *fc = g_strdup_printf( "[0:a]%s[m];[m][1:a]amix=inputs=2:duration=longest:normalize=0,alimiter=limit=0.95[o]",
									 ( duck && *duck ) ? duck : "anull" );
		gchar *av[] = { "ffmpeg", "-v", "error", "-y", "-i", file, "-i", clips_wav, "-filter_complex", fc,
						"-map", "[o]", "-ar", "44100", out, NULL };
		if( img_audio_job( av, out, NULL ) )
		{
			g_free( file );
			file = out;
		}
		else
			g_free( out );
		g_free( fc );
	}
	g_free( clips_wav );
	g_free( duck );

	path = g_shell_quote( file );

	if (offset > 0 || img->preview_seek > 0)
	{
		/* User started the preview NOT from
		 * first slide, let's calculate the
		 * total time from the first slide
		 * up the one before the selected one */
		 
		GList *selected;
		GtkTreeIter iter;
		GtkTreeIter next_iter;
		GtkTreeModel *model;
		slide_struct *info_slide;

		gdouble t_from = img_slide_start_time( img, img->current_slide ) + img->preview_seek;
		gchar   tb[G_ASCII_DTOSTR_BUF_SIZE];

		(void)selected; (void)iter; (void)next_iter; (void)model; (void)info_slide;
		(void)selected_slide_number; (void)count; (void)time;
		cmd_line = img_player_cmdline( file, t_from );
	}
	else
		cmd_line = img_player_cmdline( file, 0 );
	g_free( path );
	g_free( file );

	g_shell_parse_argv (cmd_line, &argc, &argv, NULL);
	g_free( cmd_line );

	if( aj_defer && aj_queue && aj_queue->len > 0 )
	{
		/* the sound is still being prepared: the player starts when it is ready */
		g_strfreev( aj_player );
		aj_player = argv;
		return;
	}
	ret = g_spawn_async_with_pipes( NULL, argv, NULL,
									G_SPAWN_SEARCH_PATH | 
									G_SPAWN_DO_NOT_REAP_CHILD |
									G_SPAWN_STDOUT_TO_DEV_NULL |
									G_SPAWN_STDERR_TO_DEV_NULL,
									child_die_with_parent, NULL, &img->play_child_pid, NULL, NULL, NULL, NULL );

	/* Free argument vector */
	g_strfreev( argv );
	
	/* Let's connect a callback when the first audio file playing ends
	 * and if there is another audio to be reproduced */
	if ( ret && ! custom_mix && gtk_tree_model_iter_next( model, &iter) )
    {
		img->next_audio_iter = iter;
		img->audio_source_id = g_child_watch_add(img->play_child_pid, (GChildWatchFunc) img_play_next_audio_during_preview, img);
	}
	else if( ret )
		/* nothing plays after it: just collect it when it ends */
		g_child_watch_add( img->play_child_pid, (GChildWatchFunc)player_exited, img );

}

void img_play_next_audio_during_preview (GPid UNUSED(pid), gint UNUSED(status), img_window_struct *img)
{
	GtkTreeModel *model;
	gchar	*cmd_line, *path, *filename, *file;
	gchar 	**argv;
	gint argc;
	gboolean ret;

	g_spawn_close_pid( img->play_child_pid );
	kill (img->play_child_pid, SIGINT);

	gtk_tree_model_get(GTK_TREE_MODEL(img->music_file_liststore), &img->next_audio_iter, 0, &path, 1, &filename, -1);

	file = g_build_filename(path, filename, NULL);
	g_free(path);
	g_free(filename);

	path = g_shell_quote( file );

	cmd_line = img_player_cmdline( file, 0 );
	g_free( path );
	g_free( file );

	g_shell_parse_argv (cmd_line, &argc, &argv, NULL);

	ret = g_spawn_async_with_pipes( NULL, argv, NULL,
									G_SPAWN_SEARCH_PATH | 
									G_SPAWN_DO_NOT_REAP_CHILD |
									G_SPAWN_STDOUT_TO_DEV_NULL |
									G_SPAWN_STDERR_TO_DEV_NULL,
									child_die_with_parent, NULL, &img->play_child_pid, NULL, NULL, NULL, NULL );
	
	model = gtk_tree_view_get_model( GTK_TREE_VIEW( img->music_file_treeview ) );
	
	if (ret && img->music_preview &&
			gtk_tree_model_iter_next( model, &img->next_audio_iter ) )
		img->audio_source_id = g_child_watch_add(img->play_child_pid, (GChildWatchFunc) img_play_next_audio_during_preview, img);
	else if( ret )
		g_child_watch_add( img->play_child_pid, (GChildWatchFunc)player_exited, img );
}

void img_save_relative_filenames(GtkCheckButton *togglebutton, img_window_struct *img)
{
	if (gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(togglebutton)))
		img->relative_filenames = TRUE;
	else
		img->relative_filenames = FALSE;
}

void str_replace(gchar *str, const gchar *search, const gchar *replace)
{
	for (gchar *cursor = str; (cursor = strstr(cursor, search)) != NULL;)
	{
		memmove(cursor + strlen(replace), cursor + strlen(search), strlen(cursor) - strlen(search) + 1);
        for (gint i = 0; replace[i] != '\0'; i++)
            cursor[i] = replace[i];
        cursor += strlen(replace);
	}
}

void img_set_text_buffer_tags(img_window_struct *img)
{
	GtkTextTag *tag;

	img->tag_table = gtk_text_buffer_get_tag_table(img->slide_text_buffer);
	tag = gtk_text_tag_new("bold");
	g_object_set(tag, "weight", PANGO_WEIGHT_BOLD, NULL);
	gtk_text_tag_table_add (img->tag_table, tag);
	
	tag = gtk_text_tag_new("italic");
	g_object_set(tag, "style", PANGO_STYLE_ITALIC, NULL);
	gtk_text_tag_table_add (img->tag_table, tag);
	
	tag = gtk_text_tag_new("underline");
	g_object_set(tag, "underline", PANGO_UNDERLINE_SINGLE, NULL);
	gtk_text_tag_table_add (img->tag_table, tag);
	
	tag = gtk_text_tag_new("foreground");
	gtk_text_tag_table_add (img->tag_table, tag);
	
	tag = gtk_text_tag_new("background");
	gtk_text_tag_table_add (img->tag_table, tag);
}

void img_store_rtf_buffer_content(img_window_struct *img)
{
	/* Free the previous rich text, if any */
	g_free(img->current_slide->subtitle);
	img->current_slide->subtitle = img_text_buffer_serialize(img->slide_text_buffer,
										&img->current_slide->subtitle_length);
}

static void img_apply_rtf_color(img_window_struct *img, const gchar *subtitle,
								const gchar *attr, const gchar *tag_name,
								const gchar *property)
{
	const gchar *p;
	GtkTextTag  *tag;
	GdkRGBA      rgba;
	guint        r, g, b;

	p = strstr(subtitle, attr);
	if (!p)
		return;
	p = strstr(p, "value=\"");
	if (!p || sscanf(p + 7, "%x:%x:%x", &r, &g, &b) != 3)
		return;

	rgba.red   = MIN(r, 0xffff) / 65535.0;
	rgba.green = MIN(g, 0xffff) / 65535.0;
	rgba.blue  = MIN(b, 0xffff) / 65535.0;
	rgba.alpha = 1.0;
	tag = gtk_text_tag_table_lookup(img->tag_table, tag_name);
	if (tag)
		g_object_set(tag, property, &rgba, NULL);
}

void img_check_for_rtf_colors(img_window_struct *img, gchar *subtitle)
{
	img_apply_rtf_color(img, subtitle, "foreground-gdk", "foreground", "foreground-rgba");
	img_apply_rtf_color(img, subtitle, "background-gdk", "background", "background-rgba");
}

// Resets info_slide->p_filename to filename and removes the associated temp file if applicable
void img_slide_set_p_filename(slide_struct *info_slide, gchar *filename)
{
    if (!info_slide->p_filename) return;
    if ( g_strcmp0(info_slide->o_filename, info_slide->p_filename) ) {
	g_assert(info_slide->flipped || info_slide->angle);
	g_unlink( info_slide->p_filename );
    }
    g_free(info_slide->p_filename);
    info_slide->p_filename = filename;
}

void img_update_zoom_variables(img_window_struct *img)
{
	/* Store old zoom for calculations */
	gdouble old_zoom = img->current_point.zoom;
	gdouble fracx, fracy;
	gint    tmpoffx, tmpoffy;
		
	img->current_point.zoom = gtk_range_get_value( GTK_RANGE(img->ken_zoom) );
		
	gdouble aw  = img->video_size[0];
	gdouble ah  = img->video_size[1];
	gdouble aw2 = aw / 2;
	gdouble ah2 = ah / 2;

	fracx = (gdouble)( aw2 - img->current_point.offx ) / ( aw2 * old_zoom );
	fracy = (gdouble)( ah2 - img->current_point.offy ) / ( ah2 * old_zoom );
	img->maxoffx = aw * ( 1 - img->current_point.zoom );
	img->maxoffy = ah * ( 1 - img->current_point.zoom );
	tmpoffx = aw2 * ( 1 - fracx * img->current_point.zoom );
	tmpoffy = ah2 * ( 1 - fracy * img->current_point.zoom );

	img->current_point.offx = CLAMP( tmpoffx, img->maxoffx, 0 );
	img->current_point.offy = CLAMP( tmpoffy, img->maxoffy, 0 );
}


/* ---- preview frame size -------------------------------------------------
 * While the slideshow is being previewed (not exported) frames are rendered
 * at most 1280 pixels on the longest side, so 4K projects stay smooth. The
 * export always uses the full video size. */
#define IMG_PREVIEW_MAX_SIDE 1280
static gint preview_side = IMG_PREVIEW_MAX_SIDE;

gdouble
img_frame_k( img_window_struct *img )
{
	gint m = MAX( img->video_size[0], img->video_size[1] );

	if( ! img->preview_is_running || m <= preview_side )
		return( 1.0 );
	return( (gdouble)preview_side / m );
}

/* The preview draws its frames at the size they are shown, not at the size of
 * the video: on a modest computer a 1280 px frame scaled down to a 500 px
 * preview costs five times more for nothing (transitions, clips, titles). */
void
img_preview_choose_size( img_window_struct *img )
{
	gint    aw = gtk_widget_get_width( img->image_area ), ah = gtk_widget_get_height( img->image_area );
	gint    vw = MAX( 1, img->video_size[0] ), vh = MAX( 1, img->video_size[1] );
	gint    sf = MAX( 1, gtk_widget_get_scale_factor( img->image_area ) );
	gdouble k;

	if( aw < 50 || ah < 50 )
	{
		preview_side = IMG_PREVIEW_MAX_SIDE;
		return;
	}
	k = MIN( (gdouble)aw / vw, (gdouble)ah / vh ) * sf;
	preview_side = CLAMP( (gint)( k * MAX( vw, vh ) + 0.5 ), 360, IMG_PREVIEW_MAX_SIDE );
}

gint
img_frame_w( img_window_struct *img )
{
	gdouble k = img_frame_k( img );
	return( k == 1.0 ? img->video_size[0] : MAX( 2, ( (gint)( img->video_size[0] * k ) ) & ~1 ) );
}

gint
img_frame_h( img_window_struct *img )
{
	gdouble k = img_frame_k( img );
	return( k == 1.0 ? img->video_size[1] : MAX( 2, ( (gint)( img->video_size[1] * k ) ) & ~1 ) );
}

/* ---- language ------------------------------------------------------------ */

static gchar *
language_file( void )
{
	return( g_build_filename( g_get_user_config_dir(), "photeko", "language", NULL ) );
}

/* Called before GTK starts: the saved language wins over the system one */
void
img_language_apply( void )
{
	gchar *f = language_file(), *txt = NULL;

	if( g_file_get_contents( f, &txt, NULL, NULL ) )
	{
		g_strstrip( txt );
		if( *txt && g_strcmp0( txt, "system" ) )
			g_setenv( "LANGUAGE", txt, TRUE );
		g_free( txt );
	}
	g_free( f );
}

static void
language_chosen( GtkWidget *item, img_window_struct *img )
{
	const gchar *code = g_object_get_data( G_OBJECT( item ), "lang" );
	gchar *f = language_file(), *d = g_path_get_dirname( f );
	GtkWidget *m;

	g_mkdir_with_parents( d, 0755 );
	g_file_set_contents( f, code, -1, NULL );
	g_free( f );
	g_free( d );
	m = gtk_message_dialog_new( GTK_WINDOW( img->photeko_window ), GTK_DIALOG_MODAL, GTK_MESSAGE_INFO, GTK_BUTTONS_OK,
								"%s", _("The language will change the next time Photeko starts. Save your project, close the program and open it again.") );
	gtk_dialog_run( GTK_DIALOG( m ) );
	gtk_widget_destroy( m );
}

/* Top level menu with the languages. "English" and "Português (Brasil)" are shown in their own language on purpose. */
GtkWidget *
img_language_menu_new( img_window_struct *img )
{
	static const struct { const gchar *code, *label; } l[] = {
		{ "system", NULL }, { "en", "English" }, { "pt_BR", "Português (Brasil)" } };
	GtkWidget *top = gtk_menu_item_new_with_mnemonic( _("_Language") ), *menu = gtk_menu_new();
	guint i;

	gtk_menu_item_set_submenu( GTK_MENU_ITEM( top ), menu );
	for( i = 0; i < G_N_ELEMENTS( l ); i++ )
	{
		GtkWidget *it = gtk_menu_item_new_with_mnemonic( l[i].label ? l[i].label : _("System default") );

		g_object_set_data( G_OBJECT( it ), "lang", (gpointer)l[i].code );
		g_signal_connect( it, "activate", G_CALLBACK( language_chosen ), img );
		gtk_menu_shell_append( GTK_MENU_SHELL( menu ), it );
	}
	return( top );
}
