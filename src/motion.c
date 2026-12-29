/*
 * Photeko - one-click motion presets.
 *
 * A preset is just two stop points (start look, end look), so everything the
 * old stop point controls do keeps working on top of it.
 */
#include <math.h>
#include <glib/gi18n.h>
#include "motion.h"
#include "support.h"
#include "callbacks.h"
#include "main-window.h"

enum { M_NONE = 0, M_ZIN, M_ZOUT, M_LEFT, M_RIGHT, M_UP, M_DOWN, M_FILL };

static GtkWidget *mp_scale;           /* intensity, % */
static GtkWidget *mp_current_label;

static void
clear_points( slide_struct *s )
{
	GList *l;

	for( l = s->points; l; l = l->next )
		g_slice_free( ImgStopPoint, l->data );
	g_list_free( s->points );
	s->points = NULL;
	s->no_points = 0;
	s->cur_point = -1;
}

static void
add_point( slide_struct *s, gint time, gdouble offx, gdouble offy, gdouble zoom )
{
	ImgStopPoint *p = g_slice_new( ImgStopPoint );

	p->time = time; p->offx = offx; p->offy = offy; p->zoom = zoom;
	s->points = g_list_append( s->points, p );
	s->no_points++;
}

/* Fill factor of a slide: zoom that removes the bars */
static gdouble
fill_zoom( img_window_struct *img, slide_struct *s )
{
	gint    w, h;
	gdouble rf, ri;

	if( ! s->p_filename || ! gdk_pixbuf_get_file_info( s->p_filename, &w, &h ) )
		return( 1.0 );
	rf = (gdouble)img->video_size[0] / img->video_size[1];
	ri = (gdouble)w / h;
	return( CLAMP( MAX( rf / ri, ri / rf ), 1.0, 30.0 ) );
}

static void
apply_to_slide( img_window_struct *img, slide_struct *s, gint kind, gdouble amount )
{
	gdouble aw = img->video_size[0], ah = img->video_size[1];
	gdouble z, fz;
	gint    total, t;

	if( s->gradient || s->video_path || ! s->p_filename )
		return;
	total = MAX( 2, (gint)ceil( s->duration ) );
	t = total - 1;                        /* the last point is a short hold */
	clear_points( s );
	if( kind == M_NONE )
		return;
	z = 1.0 + amount;
	fz = fill_zoom( img, s );
	if( kind == M_FILL )
	{
		z = fz;
		add_point( s, total, aw * ( 1 - z ) / 2, ah * ( 1 - z ) / 2, z );
		s->cur_point = 0;
		return;
	}
	/* Pans need room: at least a little zoom beyond filling the frame */
	if( kind >= M_LEFT && kind <= M_DOWN )
		z = MAX( fz, 1.0 ) + amount;
	{
		gdouble cx = aw * ( 1 - z ) / 2, cy = ah * ( 1 - z ) / 2;
		gdouble mx = aw * ( 1 - z ), my = ah * ( 1 - z );

		switch( kind )
		{
		case M_ZIN:
			add_point( s, t, 0, 0, 1.0 );
			add_point( s, 1, cx, cy, z );
			break;
		case M_ZOUT:
			add_point( s, t, cx, cy, z );
			add_point( s, 1, 0, 0, 1.0 );
			break;
		case M_LEFT:   /* camera moves to the left */
			add_point( s, t, mx, cy, z );
			add_point( s, 1, 0, cy, z );
			break;
		case M_RIGHT:
			add_point( s, t, 0, cy, z );
			add_point( s, 1, mx, cy, z );
			break;
		case M_UP:
			add_point( s, t, cx, my, z );
			add_point( s, 1, cx, 0, z );
			break;
		case M_DOWN:
			add_point( s, t, cx, 0, z );
			add_point( s, 1, cx, my, z );
			break;
		}
	}
	s->cur_point = 0;
}

static void
refresh_current( img_window_struct *img )
{
	slide_struct *s = img->current_slide;

	if( ! s )
		return;
	if( s->no_points )
		s->duration = img_calc_slide_duration_points( s->points, s->no_points );
	img_update_stop_display( img, TRUE );
	img_ken_burns_update_sensitivity( img, TRUE, s->no_points );
	img_sync_timings( s, img );
	if( ! img->total_dur_id )
		img->total_dur_id = g_idle_add( (GSourceFunc)img_set_total_slideshow_duration, img );
	img_taint_project( img );
	gtk_widget_queue_draw( img->image_area );
}

static gdouble
amount( void )
{
	return( gtk_range_get_value( GTK_RANGE( mp_scale ) ) / 100.0 );
}

static void
preset_clicked( GtkButton *b, img_window_struct *img )
{
	gint kind = GPOINTER_TO_INT( g_object_get_data( G_OBJECT( b ), "kind" ) );
	gboolean all = GPOINTER_TO_INT( g_object_get_data( G_OBJECT( b ), "all" ) );
	GtkTreeModel *m = GTK_TREE_MODEL( img->thumbnail_model );
	GtkTreeIter   it;

	if( ! img->current_slide )
		return;
	img_preview_pause_for_edit( img );
	if( ! all )
	{
		/* Every selected slide, or the current one */
		GList *sel = gtk_icon_view_get_selected_items( GTK_ICON_VIEW( img->active_icon ) ), *l;
		gboolean done_cur = FALSE;

		for( l = sel; l; l = l->next )
		{
			slide_struct *s = NULL;
			if( gtk_tree_model_get_iter( m, &it, l->data ) )
			{
				gtk_tree_model_get( m, &it, 1, &s, -1 );
				if( s )
				{
					apply_to_slide( img, s, kind, amount() );
					if( s == img->current_slide ) done_cur = TRUE;
				}
			}
		}
		g_list_free_full( sel, (GDestroyNotify)gtk_tree_path_free );
		if( ! done_cur )
			apply_to_slide( img, img->current_slide, kind, amount() );
	}
	else if( gtk_tree_model_get_iter_first( m, &it ) )
	{
		do
		{
			slide_struct *s = NULL;
			gtk_tree_model_get( m, &it, 1, &s, -1 );
			if( s )
				apply_to_slide( img, s, kind, amount() );
		}
		while( gtk_tree_model_iter_next( m, &it ) );
	}
	refresh_current( img );
}

static void
intensity_changed( GtkRange *r, img_window_struct *img )
{
	(void)r; (void)img;
}

GtkWidget *
img_motion_panel_new( img_window_struct *img )
{
	GtkWidget *box = gtk_box_new( GTK_ORIENTATION_VERTICAL, 6 );
	GtkWidget *grid = gtk_grid_new();
	GtkWidget *row, *l, *all;
	struct { gint kind; const gchar *icon; const gchar *label; } p[] =
	{
		{ M_ZIN,   "zoom-in-symbolic",       N_("Zoom in")   },
		{ M_ZOUT,  "zoom-out-symbolic",      N_("Zoom out")  },
		{ M_LEFT,  "go-previous-symbolic",   N_("Pan left")  },
		{ M_RIGHT, "go-next-symbolic",       N_("Pan right") },
		{ M_UP,    "go-up-symbolic",         N_("Pan up")    },
		{ M_DOWN,  "go-down-symbolic",       N_("Pan down")  },
		{ M_FILL,  "view-fullscreen-symbolic", N_("Fill")    },
		{ M_NONE,  "edit-clear-symbolic",    N_("No motion") }
	};
	guint i;

	l = gtk_label_new( _("One click on the selected slides:") );
	gtk_label_set_xalign( GTK_LABEL( l ), 0 );
	gtk_box_pack_start( GTK_BOX( box ), l, FALSE, FALSE, 0 );

	gtk_grid_set_row_spacing( GTK_GRID( grid ), 6 );
	gtk_grid_set_column_spacing( GTK_GRID( grid ), 6 );
	gtk_grid_set_column_homogeneous( GTK_GRID( grid ), TRUE );
	for( i = 0; i < G_N_ELEMENTS( p ); i++ )
	{
		GtkWidget *b = gtk_button_new();
		GtkWidget *c = gtk_box_new( GTK_ORIENTATION_VERTICAL, 2 );

		gtk_box_append( GTK_BOX( c ), gtk_image_new_from_icon_name( p[i].icon ) );
		gtk_box_append( GTK_BOX( c ), gtk_label_new( gettext( p[i].label ) ) );
		gtk_button_set_child( GTK_BUTTON( b ), c );
		g_object_set_data( G_OBJECT( b ), "kind", GINT_TO_POINTER( p[i].kind ) );
		g_signal_connect( b, "clicked", G_CALLBACK( preset_clicked ), img );
		gtk_grid_attach( GTK_GRID( grid ), b, i % 3, i / 3, 1, 1 );
	}
	gtk_box_pack_start( GTK_BOX( box ), grid, FALSE, FALSE, 0 );

	mp_scale = gtk_scale_new_with_range( GTK_ORIENTATION_HORIZONTAL, 5, 60, 1 );
	gtk_scale_set_digits( GTK_SCALE( mp_scale ), 0 );
	gtk_range_set_value( GTK_RANGE( mp_scale ), 25 );
	gtk_widget_set_hexpand( mp_scale, TRUE );
	g_signal_connect( mp_scale, "value-changed", G_CALLBACK( intensity_changed ), img );
	row = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 6 );
	l = gtk_label_new( _("Strength (%):") );
	gtk_label_set_xalign( GTK_LABEL( l ), 0 );
	gtk_box_pack_start( GTK_BOX( row ), l, FALSE, FALSE, 0 );
	gtk_box_pack_start( GTK_BOX( row ), mp_scale, TRUE, TRUE, 0 );
	gtk_box_pack_start( GTK_BOX( box ), row, FALSE, FALSE, 0 );
	gtk_widget_set_tooltip_text( mp_scale, _("How far the picture zooms or pans. Click a preset again after changing it.") );

	all = gtk_menu_button_new();
	gtk_menu_button_set_label( GTK_MENU_BUTTON( all ), _("Apply to all slides...") );
	{
		GtkWidget *pop = gtk_popover_new();
		GtkWidget *v = gtk_box_new( GTK_ORIENTATION_VERTICAL, 4 );

		for( i = 0; i < G_N_ELEMENTS( p ); i++ )
		{
			GtkWidget *b = gtk_button_new_with_label( gettext( p[i].label ) );
			g_object_set_data( G_OBJECT( b ), "kind", GINT_TO_POINTER( p[i].kind ) );
			g_object_set_data( G_OBJECT( b ), "all", GINT_TO_POINTER( 1 ) );
			g_signal_connect( b, "clicked", G_CALLBACK( preset_clicked ), img );
			g_signal_connect_swapped( b, "clicked", G_CALLBACK( gtk_popover_popdown ), pop );
			gtk_box_append( GTK_BOX( v ), b );
		}
		gtk_popover_set_child( GTK_POPOVER( pop ), v );
		gtk_menu_button_set_popover( GTK_MENU_BUTTON( all ), pop );
	}
	gtk_box_pack_start( GTK_BOX( box ), all, FALSE, FALSE, 0 );
	(void)mp_current_label;
	return( box );
}
