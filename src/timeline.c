/*
 * Photeko - timeline
 */
#include <math.h>
#include <string.h>
#include <glib/gi18n.h>
#include "timeline.h"
#include "media.h"
#include "main-window.h"
#include "support.h"
#include "callbacks.h"
#include "musicmix.h"
#include "video.h"
#include "template.h"

#define RULER_H   24
#define SLIDE_H   66
#define CLIP_H    16
#define TITLE_H   16
#define TITLES_H  ( 2 * TITLE_H + GAP )   /* T1 and T2 */
#define MUSIC_H   26
#define GAP       6
#define PAD_L     12
#define TOP_PAD   4
#define MUSIC_STEP  ( MUSIC_H + 3 )
#define LANE_TOTAL ( TOP_PAD + RULER_H + GAP + SLIDE_H + GAP + TITLES_H + GAP + CLIP_H + GAP + MUSIC_H + ( MUSIC_LANES - 1 ) * MUSIC_STEP + 8 )
#define EDGE      7      /* grab zone of an edge, in pixels */
#define MIN_STILL 0.5

typedef struct
{
	slide_struct *s;
	gint          index;
	gdouble       t_trans;   /* start of the transition into this slide */
	gdouble       t_still;   /* start of the still part */
	gdouble       d_trans;
	gdouble       d_still;
	GdkPixbuf    *thumb;
	gboolean      selected;
} Block;

static img_window_struct *G = NULL;
static GtkWidget *tl_fit, *tl_area, *tl_scroll, *tl_zoom, *tl_thumbs, *tl_toggle_thumbs, *tl_toggle_tl, *tl_hint;
static gdouble    pps = 40;            /* pixels per second */
static gboolean   dirty = TRUE;
static guint      tick_id = 0;

/* drag state */
enum { D_NONE = 0, D_STILL, D_TRANS, D_MOVE, D_MSTART, D_MFIN, D_MFOUT, D_TBODY, D_TLEFT, D_TRIGHT, D_MCUTL, D_MCUTR, D_SEEK };
static gint     drag_kind = D_NONE;
static gint     drag_index = -1;
static gdouble  drag_start_x, drag_start_val;
static gdouble  drop_t = -1;            /* where a moved slide would land, seconds */
static gint     drop_index = -1;
static gboolean drag_moved = FALSE;
static gdouble  drag_tstart, drag_tfin, drag_tfout;   /* music track values at drag begin */
static gboolean drag_tmanual;
static gdouble  drag_y0;                /* where a music drag began, to move it to another row */
static gdouble  drag_tin, drag_tdur;
static GtkWidget *pv_clock = NULL;      /* clock under the preview (main window) */
static gdouble    pv_clock_t = -2;
static gdouble    drop_x = -1;          /* where files being dragged over the timeline would go */
static gint       drop_row = -1;
static gdouble  cursor_t = -1;          /* time marked by clicking the ruler */
static gboolean sel_tool = FALSE;      /* Select tool: dragging on any row selects a part */
static gdouble  rng_a = -1, rng_b = -1; /* range selected by dragging on the ruler */
static gboolean zone_keys = FALSE;      /* the range was set with I / O (Kdenlive zone) */
static GtkWidget *tl_play_btn, *tl_time_lbl, *tl_rew_btn;
static gint     sel_track = -1;         /* selected music track */
static GtkWidget *tl_split_btn, *tl_del_btn;
static gdouble  drag_w0, drag_w1;      /* title window at drag begin */

/* ---- Kdenlive-style editing tools ------------------------------------------ */

/* Tools, in the order of the tool menu. Keys as in Kdenlive where they do not
 * clash with Photeko: X razor, M spacer, Escape back to Select. */
enum { TOOL_SELECT = 0, TOOL_RANGE, TOOL_RAZOR, TOOL_SPACER, TOOL_RIPPLE, TOOL_ROLL, TOOL_SLIP, TOOL_N };
static gint      tool = TOOL_SELECT;
static GtkWidget *tl_vs = NULL;
static GtkWidget *tl_tool_dd = NULL, *tl_snap_btn = NULL, *tl_mark_btn = NULL, *tl_head = NULL, *tl_row = NULL;
static GPtrArray *tl_only = NULL;       /* widgets shown only in timeline view */
static gboolean  snap_on = TRUE;        /* magnet: edges stick to edit points, markers and the mark */
static gdouble   snap_line = -1;
static gint      drag_layer = -1;       /* title layer being dragged (also left out of the snap points) */
static gint      last_pick = 0;         /* what was clicked last: 0 slide, 1 music, 2 title */        /* where the last drag snapped (drawn while dragging) */
static gdouble   hover_x = -1, hover_y = -1;
static gboolean  hover_shift = FALSE;

/* rows of the timeline, for the track headers (lock and mute switches) */
enum { ROW_SLIDES = 0, ROW_TITLE, ROW_CLIP, ROW_MUSIC0, ROW_TITLE2 = ROW_MUSIC0 + MUSIC_LANES, ROW_N };
#define IS_MUSIC_ROW( r ) ( ( r ) >= ROW_MUSIC0 && ( r ) < ROW_MUSIC0 + MUSIC_LANES )
#define IS_TITLE_ROW( r ) ( ( r ) == ROW_TITLE || ( r ) == ROW_TITLE2 )
static gint      lock_mask = 0;         /* bit n = row n locked */

/* timeline markers (Kdenlive guides), saved in the project */
typedef struct { gdouble t; gchar *name; } Marker;
static GArray   *markers = NULL;

/* new drag kinds of the tools */
enum { D_RAZOR = 100, D_SPACER, D_RIP_STILL, D_RIP_TRANS, D_RIP_MEND, D_RIP_MSTART, D_ROLL_SLIDE, D_ROLL_MUSIC, D_SLIP_CLIP, D_SLIP_MUSIC };
static GArray   *mv_idx = NULL;         /* music tracks moved along by spacer / ripple */
static GArray   *mv_start = NULL;       /* their start at drag begin */
static gdouble   mv_min = 0;            /* most they can move left */
static gdouble   tool_shift = 0;        /* how far the current tool drag moved things, s */
static gint      roll_b = -1;           /* second item of a roll (slide index or music track) */
static gdouble   roll_d0, roll_d1, roll_in1, roll_st1, roll_vs0, roll_vs1;
static GArray   *mk_orig = NULL;        /* marker times at drag begin (they follow ripple and spacer) */
static gdouble   mk_from = -1;          /* markers at or after this time follow; -1 = none */

/* ---- model helpers ------------------------------------------------------ */

/* Lanes of the music tracks (A2, A3, A4); the same rule the export uses
 * to mute a lane. Free with g_free. */
static gint *
lanes_of( GArray *tr )
{
	gint *l = g_new0( gint, MAX( 1, tr->len ) );

	img_music_lanes( tr, l );
	return( l );
}

static GArray *
blocks_build( gdouble *total )
{
	GArray       *a = g_array_new( FALSE, TRUE, sizeof( Block ) );
	GtkTreeModel *m = GTK_TREE_MODEL( G->thumbnail_model );
	GtkTreeIter   it;
	gdouble       off = 0;
	gint          i = 0;
	GList        *sel = gtk_icon_view_get_selected_items( GTK_ICON_VIEW( G->thumbnail_iconview ) ), *l;

	if( gtk_tree_model_get_iter_first( m, &it ) )
		do
		{
			Block b;
			memset( &b, 0, sizeof( b ) );
			gtk_tree_model_get( m, &it, 0, &b.thumb, 1, &b.s, -1 );
			b.index = i;
			b.d_trans = b.s->render ? b.s->speed : 0;
			b.t_trans = off;
			b.t_still = off + b.d_trans;
			b.d_still = b.s->duration;
			for( l = sel; l; l = l->next )
				if( gtk_tree_path_get_indices( l->data )[0] == i )
					b.selected = TRUE;
			off = b.t_still + b.d_still;
			g_array_append_val( a, b );
			if( b.thumb )
				g_object_unref( b.thumb );   /* the model still owns it */
			i++;
		}
		while( gtk_tree_model_iter_next( m, &it ) );
	g_list_free_full( sel, (GDestroyNotify)gtk_tree_path_free );
	if( G->final_transition.render && G->bye_bye_transition )
		off += G->final_transition.speed;
	*total = off;
	return( a );
}

/* window of a title inside its slide's still part, in seconds */

static gdouble
music_total( void )
{
	return( img_music_end( G ) );
}

static void
update_size( gdouble total )
{
	gdouble span = MAX( total, music_total() ) + 3;

	gtk_drawing_area_set_content_width( GTK_DRAWING_AREA( tl_area ), (gint)( PAD_L * 2 + span * pps ) );
}

/* ---- drawing -------------------------------------------------------------- */

static void
rrect( cairo_t *cr, gdouble x, gdouble y, gdouble w, gdouble h, gdouble r )
{
	r = MIN( r, MIN( w, h ) / 2 );
	cairo_new_sub_path( cr );
	cairo_arc( cr, x + w - r, y + r, r, -G_PI / 2, 0 );
	cairo_arc( cr, x + w - r, y + h - r, r, 0, G_PI / 2 );
	cairo_arc( cr, x + r, y + h - r, r, G_PI / 2, G_PI );
	cairo_arc( cr, x + r, y + r, r, G_PI, 3 * G_PI / 2 );
	cairo_close_path( cr );
}

static void
text_at( cairo_t *cr, const gchar *txt, gdouble x, gdouble y, gdouble size, gdouble maxw,
		 gdouble r, gdouble g, gdouble b, gdouble a, gboolean bold )
{
	PangoLayout *l = pango_cairo_create_layout( cr );
	PangoFontDescription *fd = pango_font_description_from_string( bold ? "Sans Bold 9" : "Sans 9" );

	pango_font_description_set_absolute_size( fd, size * PANGO_SCALE );
	pango_layout_set_font_description( l, fd );
	pango_layout_set_text( l, txt, -1 );
	pango_layout_set_width( l, (gint)( maxw * PANGO_SCALE ) );
	pango_layout_set_ellipsize( l, PANGO_ELLIPSIZE_END );
	cairo_set_source_rgba( cr, r, g, b, a );
	cairo_move_to( cr, x, y );
	pango_cairo_show_layout( cr, l );
	pango_font_description_free( fd );
	g_object_unref( l );
}

static gchar *
fmt_time( gdouble t )
{
	gint s = (gint)floor( t + 0.001 );
	return( g_strdup_printf( "%d:%02d", s / 60, s % 60 ) );
}

static gdouble
step_for( gdouble p )
{
	static const gdouble steps[] = { 1, 2, 5, 10, 15, 30, 60, 120, 300 };
	guint i;

	for( i = 0; i < G_N_ELEMENTS( steps ); i++ )
		if( steps[i] * p >= 70 )
			return( steps[i] );
	return( 600 );
}

/* current playing position, or -1 */
static gdouble
playhead( GArray *blocks )
{
	guint i;

	if( ! G->preview_is_running || ! G->current_slide || G->preview_fps <= 0 )
		return( -1 );
	for( i = 0; i < blocks->len; i++ )
	{
		Block *b = &g_array_index( blocks, Block, i );
		if( b->s == G->current_slide )
			return( b->t_trans + (gdouble)G->slide_cur_frame / G->preview_fps );
	}
	return( -1 );
}

/* ---- Kdenlive tools: rows, locks, snapping, markers ------------------------- */

static gdouble y_of_slides( void ) { return( TOP_PAD + RULER_H + GAP ); }
static gdouble y_of_title( void )  { return( y_of_slides() + SLIDE_H + GAP ); }
static gdouble y_of_clip( void )   { return( y_of_title() + TITLES_H + GAP ); }
static gdouble y_of_lane( gint ln ) { return( y_of_title() + ln * ( TITLE_H + GAP ) ); }
static gdouble y_of_music( void )  { return( y_of_clip() + CLIP_H + GAP ); }

static gdouble
x2t( gdouble x )
{
	return( MAX( 0, ( x - PAD_L ) / pps ) );
}

/* row under y (ROW_*), or -1 for the ruler and the gaps */
static gint
row_at( gdouble y )
{
	gdouble ym = y_of_music();
	gint    ln;

	if( y >= y_of_slides() - 3 && y <= y_of_slides() + SLIDE_H + 3 )
		return( ROW_SLIDES );
	if( y >= y_of_lane( 0 ) - 2 && y <= y_of_lane( 0 ) + TITLE_H + GAP / 2.0 )
		return( ROW_TITLE );
	if( y > y_of_lane( 1 ) - GAP / 2.0 && y <= y_of_lane( 1 ) + TITLE_H + 2 )
		return( ROW_TITLE2 );
	if( y >= y_of_clip() - 2 && y <= y_of_clip() + CLIP_H + 2 )
		return( ROW_CLIP );
	for( ln = 0; ln < MUSIC_LANES; ln++ )
		if( y >= ym + ln * MUSIC_STEP - 2 && y <= ym + ln * MUSIC_STEP + MUSIC_H + 2 )
			return( ROW_MUSIC0 + ln );
	return( -1 );
}

static gboolean
row_locked( gint row )
{
	return( row >= 0 && ( lock_mask & ( 1 << row ) ) != 0 );
}

/* lane (0..MUSIC_LANES-1) of music track @idx */
static gint
track_lane( gint idx )
{
	GArray *tr = img_music_tracks( G );
	gint   *l, r = 0;

	if( idx >= 0 && idx < (gint)tr->len )
	{
		l = lanes_of( tr );
		r = l[idx];
		g_free( l );
	}
	img_music_tracks_free( tr );
	return( r );
}

static gboolean
track_locked( gint idx )
{
	return( idx >= 0 && row_locked( ROW_MUSIC0 + track_lane( idx ) ) );
}

static void
markers_ensure( void )
{
	if( ! markers )
		markers = g_array_new( FALSE, TRUE, sizeof( Marker ) );
}

static void
markers_clear( void )
{
	guint i;

	markers_ensure();
	for( i = 0; i < markers->len; i++ )
		g_free( g_array_index( markers, Marker, i ).name );
	g_array_set_size( markers, 0 );
}

static gint
marker_cmp( gconstpointer a, gconstpointer b )
{
	gdouble d = ( (const Marker *)a )->t - ( (const Marker *)b )->t;
	return( d < 0 ? -1 : ( d > 0 ? 1 : 0 ) );
}

/* index of the marker within @tol seconds of @t, or -1 */
static gint
marker_near( gdouble t, gdouble tol )
{
	guint i;
	gint  best = -1;
	gdouble bd = tol;

	markers_ensure();
	for( i = 0; i < markers->len; i++ )
	{
		gdouble d = fabs( g_array_index( markers, Marker, i ).t - t );
		if( d <= bd )
		{
			bd = d;
			best = (gint)i;
		}
	}
	return( best );
}

static gint
marker_add( gdouble t, const gchar *name )
{
	Marker m;
	guint  i;

	markers_ensure();
	m.t = MAX( 0, floor( t * 100 + 0.5 ) / 100 );
	m.name = name ? g_strdup( name ) : g_strdup_printf( _("Marker %d"), (gint)markers->len + 1 );
	g_array_append_val( markers, m );
	g_array_sort( markers, marker_cmp );
	for( i = 0; i < markers->len; i++ )
		if( g_array_index( markers, Marker, i ).t == m.t )
			return( (gint)i );
	return( 0 );
}

static void
marker_remove( gint i )
{
	markers_ensure();
	if( i < 0 || i >= (gint)markers->len )
		return;
	g_free( g_array_index( markers, Marker, i ).name );
	g_array_remove_index( markers, i );
}

static void
add_unique( GArray *a, gdouble v )
{
	g_array_append_val( a, v );
}

/* Edit points: start, slide and transition edges, music edges (except track
 * @skip_music; -2 = no music at all), the end, the marked time and markers. */
static GArray *
snap_points( gint skip_music, gboolean with_cursor, gboolean with_markers )
{
	GArray *p = g_array_new( FALSE, FALSE, sizeof( gdouble ) );
	GArray *bl;
	gdouble total;
	guint   i;

	add_unique( p, 0 );
	bl = blocks_build( &total );
	for( i = 0; i < bl->len; i++ )
	{
		Block *b = &g_array_index( bl, Block, i );

		add_unique( p, b->t_trans );
		add_unique( p, b->t_still );
		add_unique( p, b->t_still + b->d_still );
	}
	for( i = 0; i < (guint)img_layers_count(); i++ )
	{
		ImgLayer *l = img_layer_nth( (gint)i );
		if( (gint)i == drag_layer )
			continue;
		add_unique( p, l->start );
		add_unique( p, l->start + l->dur );
	}
	add_unique( p, total );
	g_array_free( bl, TRUE );
	if( skip_music != -2 )
	{
		GArray *tr = img_music_tracks( G );

		for( i = 0; i < tr->len; i++ )
		{
			MusicTrack *t = &g_array_index( tr, MusicTrack, i );
			if( (gint)i == skip_music )
				continue;
			add_unique( p, t->start );
			add_unique( p, t->start + t->dur );
		}
		img_music_tracks_free( tr );
	}
	if( with_cursor && cursor_t >= 0 )
		add_unique( p, cursor_t );
	if( with_markers && markers )
		for( i = 0; i < markers->len; i++ )
			add_unique( p, g_array_index( markers, Marker, i ).t );
	return( p );
}

/* Magnet: moves @t to the nearest edit point within 8 pixels. */
static gdouble
snap_time( gdouble t, gint skip_music, gboolean with_cursor )
{
	GArray *p;
	gdouble best = t, bd = 8.0 / pps;
	guint   i;

	snap_line = -1;
	if( ! snap_on )
		return( t );
	p = snap_points( skip_music, with_cursor, TRUE );
	for( i = 0; i < p->len; i++ )
	{
		gdouble v = g_array_index( p, gdouble, i ), d = fabs( v - t );
		if( d < bd )
		{
			bd = d;
			best = v;
			snap_line = v;
		}
	}
	g_array_free( p, TRUE );
	return( best );
}

/* Snaps whichever edge of [a, b] (moving together) is closer; returns the shift. */
static gdouble
snap_pair( gdouble a, gdouble b, gint skip_music )
{
	gdouble sa, sb, la, lb;

	sa = snap_time( a, skip_music, TRUE ) - a;
	la = snap_line;
	sb = snap_time( b, skip_music, TRUE ) - b;
	lb = snap_line;
	if( la >= 0 && ( lb < 0 || fabs( sa ) <= fabs( sb ) ) )
	{
		snap_line = la;
		return( sa );
	}
	snap_line = lb;
	return( lb >= 0 ? sb : 0 );
}

static void
stripes( cairo_t *cr, gdouble x, gdouble y, gdouble w, gdouble h )
{
	gdouble xx;

	cairo_save( cr );
	cairo_rectangle( cr, x, y, w, h );
	cairo_clip( cr );
	cairo_set_source_rgba( cr, 0.05, 0.02, 0.08, 0.30 );
	cairo_paint( cr );
	cairo_set_source_rgba( cr, 1, 1, 1, 0.10 );
	cairo_set_line_width( cr, 3 );
	for( xx = x - h; xx < x + w; xx += 12 )
	{
		cairo_move_to( cr, xx, y + h );
		cairo_line_to( cr, xx + h, y );
	}
	cairo_stroke( cr );
	cairo_restore( cr );
}

static void
row_band( gint row, gdouble *y, gdouble *h )
{
	switch( row )
	{
		case ROW_SLIDES: *y = y_of_slides(); *h = SLIDE_H; break;
		case ROW_TITLE:  *y = y_of_lane( 0 ); *h = TITLE_H; break;
		case ROW_TITLE2: *y = y_of_lane( 1 ); *h = TITLE_H; break;
		case ROW_CLIP:   *y = y_of_clip();   *h = CLIP_H;  break;
		default:         *y = y_of_music() + ( row - ROW_MUSIC0 ) * MUSIC_STEP; *h = MUSIC_H; break;
	}
}

static const gchar *
tool_name( gint t )
{
	switch( t )
	{
		case TOOL_RANGE:  return( _("Range") );
		case TOOL_RAZOR:  return( _("Razor") );
		case TOOL_SPACER: return( _("Spacer") );
		case TOOL_RIPPLE: return( _("Ripple") );
		case TOOL_ROLL:   return( _("Roll") );
		case TOOL_SLIP:   return( _("Slip") );
		default:          return( _("Select") );
	}
}

/* markers, locked rows, razor line, snap line and the value of a tool drag */
static void
draw_tool_overlays( cairo_t *cr, gint w, gint h, GArray *blocks, gdouble total )
{
	gint    r;
	guint   i;
	gdouble y_ruler = TOP_PAD;
	(void)blocks; (void)total;

	for( r = 0; r < ROW_N; r++ )
		if( row_locked( r ) )
		{
			gdouble y, hh;
			row_band( r, &y, &hh );
			stripes( cr, 4, y - 1, w - 8, hh + 2 );
		}

	/* markers: a flag on the ruler and a dashed line through the rows */
	if( markers )
		for( i = 0; i < markers->len; i++ )
		{
			Marker *m = &g_array_index( markers, Marker, i );
			gdouble x = floor( PAD_L + m->t * pps ) + 0.5, dash[2] = { 3, 3 };

			cairo_set_source_rgba( cr, 0.35, 0.90, 0.45, 0.85 );
			cairo_set_line_width( cr, 1 );
			cairo_set_dash( cr, dash, 2, 0 );
			cairo_move_to( cr, x, y_ruler + RULER_H );
			cairo_line_to( cr, x, h - 4 );
			cairo_stroke( cr );
			cairo_set_dash( cr, NULL, 0, 0 );
			cairo_set_source_rgba( cr, 0.35, 0.90, 0.45, 1 );
			cairo_move_to( cr, x - 0.5, y_ruler + 1 );
			cairo_line_to( cr, x + 9, y_ruler + 1 );
			cairo_line_to( cr, x + 6, y_ruler + 6 );
			cairo_line_to( cr, x + 9, y_ruler + 11 );
			cairo_line_to( cr, x - 0.5, y_ruler + 11 );
			cairo_close_path( cr );
			cairo_fill( cr );
			cairo_rectangle( cr, x - 0.5, y_ruler + 1, 1.5, RULER_H - 1 );
			cairo_fill( cr );
			if( m->name && *m->name )
			{
				gdouble room = 90;
				PangoLayout *pl = pango_cairo_create_layout( cr );
				PangoFontDescription *fd = pango_font_description_from_string( "Sans Bold 9" );
				gint tw, th;

				if( i + 1 < markers->len )
					room = MIN( room, ( g_array_index( markers, Marker, i + 1 ).t - m->t ) * pps - 14 );
				pango_font_description_set_absolute_size( fd, 10 * PANGO_SCALE );
				pango_layout_set_font_description( pl, fd );
				pango_layout_set_text( pl, m->name, -1 );
				pango_layout_get_pixel_size( pl, &tw, &th );
				pango_font_description_free( fd );
				g_object_unref( pl );
				room = MIN( room, tw + 8 );
				if( room > 16 )
				{
					/* a label on the flag, under the ruler times */
					cairo_set_source_rgba( cr, 0.12, 0.45, 0.2, 0.95 );
					rrect( cr, x + 1, y_ruler + 12, room, 13, 3 );
					cairo_fill( cr );
					text_at( cr, m->name, x + 5, y_ruler + 12, 10, room - 6, 1, 1, 1, 1, TRUE );
				}
			}
		}

	/* razor: where the cut would go */
	if( tool == TOOL_RAZOR && hover_x >= 0 && drag_kind == D_NONE )
	{
		gdouble t = snap_time( x2t( hover_x ), -1, TRUE ), x, y, hh;
		gint    row = row_at( hover_y );
		gchar   lab[32];

		if( snap_line < 0 )
			t = floor( t * 10 + 0.5 ) / 10;
		x = floor( PAD_L + t * pps ) + 0.5;
		if( hover_shift || row < 0 || row == ROW_TITLE )
		{
			y = y_of_slides() - 3;
			hh = h - 4 - y;
		}
		else
		{
			if( row == ROW_CLIP )
				row = ROW_SLIDES;
			row_band( row, &y, &hh );
			if( row == ROW_SLIDES )
				hh += GAP + TITLES_H + GAP + CLIP_H;
		}
		cairo_set_source_rgba( cr, 1, 0.25, 0.3, 1 );
		cairo_set_line_width( cr, 2 );
		cairo_move_to( cr, x, y );
		cairo_line_to( cr, x, y + hh );
		cairo_stroke( cr );
		g_snprintf( lab, sizeof lab, "%d:%05.2f", (gint)t / 60, t - 60 * ( (gint)t / 60 ) );
		text_at( cr, lab, x + 4, y_ruler + 10, 10, 70, 1, 0.35, 0.4, 1, TRUE );
		snap_line = -1;
	}

	/* where a drag snapped */
	if( drag_kind != D_NONE && snap_line >= 0 )
	{
		gdouble x = floor( PAD_L + snap_line * pps ) + 0.5;
		cairo_set_source_rgba( cr, 1, 1, 1, 0.95 );
		cairo_set_line_width( cr, 1.5 );
		cairo_move_to( cr, x, y_ruler );
		cairo_line_to( cr, x, h - 4 );
		cairo_stroke( cr );
	}

	/* value of a tool drag, next to the pointer */
	if( drag_kind >= D_SPACER )
	{
		gchar lab[64];

		lab[0] = 0;
		if( drag_kind == D_SLIP_CLIP || drag_kind == D_SLIP_MUSIC )
			g_snprintf( lab, sizeof lab, _("Start in file: %.2f s"), drag_start_val + tool_shift );
		else
			g_snprintf( lab, sizeof lab, "%+.2f s", tool_shift );
		cairo_set_source_rgba( cr, 0, 0, 0, 0.7 );
		rrect( cr, hover_x + 12, y_ruler + 2, 150, 18, 5 );
		cairo_fill( cr );
		text_at( cr, lab, hover_x + 18, y_ruler + 4, 11, 140, 1, 1, 1, 1, TRUE );
	}
	(void)tool_name;
}

static void draw_body( cairo_t *cr, gint w, gint h, gboolean with_playhead );

/* While the preview plays, the timeline is painted once per slide into a
 * picture, and each frame only the playhead is drawn over it. */
static cairo_surface_t *pv_cache = NULL;
static slide_struct    *pv_cache_slide = NULL;

static void
draw_playhead_only( cairo_t *cr, gint h )
{
	GArray *bl;
	gdouble total, ph, y_ruler = TOP_PAD;

	bl = blocks_build( &total );
	ph = playhead( bl );
	g_array_free( bl, TRUE );
	if( ph >= 0 )
	{
		gdouble x = PAD_L + ph * pps;
		GtkAdjustment *adj = gtk_scrolled_window_get_hadjustment( GTK_SCROLLED_WINDOW( tl_scroll ) );
		gdouble v = gtk_adjustment_get_value( adj ), ps = gtk_adjustment_get_page_size( adj );

		cairo_set_source_rgba( cr, 1, 0.9, 0.2, 1 );
		cairo_rectangle( cr, x - 1, y_ruler, 2, h - y_ruler - 4 );
		cairo_fill( cr );
		cairo_move_to( cr, x - 6, y_ruler );
		cairo_line_to( cr, x + 6, y_ruler );
		cairo_line_to( cr, x, y_ruler + 9 );
		cairo_close_path( cr );
		cairo_fill( cr );
		if( x > v + ps - 40 || x < v )
			gtk_adjustment_set_value( adj, MAX( 0, x - 60 ) );
	}
}

static gint pv_cache_x0 = 0;

static void
draw_cb( GtkDrawingArea *area, cairo_t *cr, gint w, gint h, gpointer data )
{
	(void)area; (void)data;
	if( ! G )
		return;
	if( G->preview_is_running )
	{
		/* only the visible part is kept: a long song makes the whole timeline
		 * wider than the largest picture cairo can make (32767 px) */
		GtkAdjustment *adj = gtk_scrolled_window_get_hadjustment( GTK_SCROLLED_WINDOW( tl_scroll ) );
		gint x0 = MAX( 0, (gint)floor( gtk_adjustment_get_value( adj ) ) );
		gint cw = MIN( w - x0, (gint)ceil( gtk_adjustment_get_page_size( adj ) ) + 2 );

		if( cw > 0 && cw < 16384 && h > 0 && h < 16384 )
		{
			if( ! pv_cache || cairo_image_surface_get_width( pv_cache ) != cw ||
				cairo_image_surface_get_height( pv_cache ) != h || pv_cache_slide != G->current_slide ||
				pv_cache_x0 != x0 )
			{
				cairo_t *c2;

				if( pv_cache )
					cairo_surface_destroy( pv_cache );
				pv_cache = cairo_image_surface_create( CAIRO_FORMAT_ARGB32, cw, h );
				c2 = cairo_create( pv_cache );
				cairo_rectangle( c2, 0, 0, cw, h );
				cairo_clip( c2 );
				cairo_translate( c2, -x0, 0 );
				draw_body( c2, w, h, FALSE );
				cairo_destroy( c2 );
				pv_cache_slide = G->current_slide;
				pv_cache_x0 = x0;
			}
			if( cairo_surface_status( pv_cache ) == CAIRO_STATUS_SUCCESS )
			{
				cairo_set_source_surface( cr, pv_cache, x0, 0 );
				cairo_paint( cr );
				draw_playhead_only( cr, h );
				return;
			}
		}
	}
	if( pv_cache )
	{
		cairo_surface_destroy( pv_cache );
		pv_cache = NULL;
		pv_cache_slide = NULL;
	}
	draw_body( cr, w, h, TRUE );
}

static void
draw_body( cairo_t *cr, gint w, gint h, gboolean with_playhead )
{
	GdkRGBA   fg;
	GArray   *blocks;
	gdouble   total, t, step, y_ruler, y_slide, y_title, y_clip, y_music, ph;
	guint     i;

	gtk_widget_get_color( GTK_WIDGET( tl_area ), &fg );
	blocks = blocks_build( &total );
	update_size( total );

	y_ruler = TOP_PAD;
	y_slide = y_ruler + RULER_H + GAP;
	y_title = y_slide + SLIDE_H + GAP;
	y_clip = y_title + TITLES_H + GAP;
	y_music = y_clip + CLIP_H + GAP;

	/* lane backgrounds */
	cairo_set_source_rgba( cr, fg.red, fg.green, fg.blue, 0.06 );
	rrect( cr, 4, y_slide - 3, w - 8, SLIDE_H + 6, 8 ); cairo_fill( cr );
	rrect( cr, 4, y_title - 1, w - 8, TITLE_H + 2, 5 ); cairo_fill( cr );
	rrect( cr, 4, y_title + TITLE_H + GAP - 1, w - 8, TITLE_H + 2, 5 ); cairo_fill( cr );
	rrect( cr, 4, y_clip - 1, w - 8, CLIP_H + 2, 5 ); cairo_fill( cr );
	{
		gint ln;
		for( ln = 0; ln < MUSIC_LANES; ln++ )
		{
			rrect( cr, 4, y_music + ln * MUSIC_STEP - 1, w - 8, MUSIC_H + 2, 6 ); cairo_fill( cr );
		}
	}

	/* ruler */
	step = step_for( pps );
	for( t = 0; t * pps + PAD_L < w; t += step )
	{
		gdouble x = PAD_L + t * pps;
		gchar  *lab = fmt_time( t );

		cairo_set_source_rgba( cr, fg.red, fg.green, fg.blue, 0.45 );
		cairo_rectangle( cr, floor( x ), y_ruler + RULER_H - 8, 1, 8 );
		cairo_fill( cr );
		text_at( cr, lab, x + 4, y_ruler + 4, 11, 60, fg.red, fg.green, fg.blue, 0.75, FALSE );
		g_free( lab );
		/* minor ticks */
		{
			gint k, n = step >= 5 ? 5 : ( step >= 2 ? 2 : 1 );
			for( k = 1; k < n; k++ )
			{
				gdouble xm = x + step * pps * k / n;
				cairo_rectangle( cr, floor( xm ), y_ruler + RULER_H - 4, 1, 4 );
				cairo_fill( cr );
			}
		}
	}
	/* end of video: dashed line */
	cairo_set_source_rgba( cr, 0.95, 0.55, 1.0, 0.9 );
	cairo_set_line_width( cr, 1.5 );
	{
		gdouble dash[2] = { 4, 4 };
		cairo_set_dash( cr, dash, 2, 0 );
		cairo_move_to( cr, floor( PAD_L + total * pps ) + 0.5, y_ruler + 6 );
		cairo_line_to( cr, floor( PAD_L + total * pps ) + 0.5, y_music + ( MUSIC_LANES - 1 ) * MUSIC_STEP + MUSIC_H );
		cairo_stroke( cr );
		cairo_set_dash( cr, NULL, 0, 0 );
	}

	/* slides */
	for( i = 0; i < blocks->len; i++ )
	{
		Block *b = &g_array_index( blocks, Block, i );
		gdouble xt = PAD_L + b->t_trans * pps, xs = PAD_L + b->t_still * pps;
		gdouble ws = MAX( 6, b->d_still * pps ), wt = b->d_trans * pps;
		gboolean cur = ( b->s == G->current_slide );

		if( drag_kind == D_MOVE && drag_moved && (gint)i == drag_index )
			cairo_push_group( cr );

		/* transition: hatched, with the following slide's picture dimmed behind */
		if( wt > 0 )
		{
			cairo_save( cr );
			rrect( cr, xt, y_slide, wt, SLIDE_H, 6 );
			cairo_clip( cr );
			cairo_set_source_rgba( cr, 0.75, 0.35, 0.95, 0.35 );
			cairo_paint( cr );
			cairo_set_source_rgba( cr, 1, 1, 1, 0.45 );
			cairo_set_line_width( cr, 2 );
			{
				gdouble xx;
				for( xx = xt - SLIDE_H; xx < xt + wt; xx += 9 )
				{
					cairo_move_to( cr, xx, y_slide + SLIDE_H );
					cairo_line_to( cr, xx + SLIDE_H, y_slide );
				}
				cairo_stroke( cr );
			}
			cairo_restore( cr );
			if( wt > 34 )
				text_at( cr, _("Transition"), xt + 4, y_slide + SLIDE_H - 16, 10, wt - 6, 1, 1, 1, 0.95, FALSE );
		}

		/* still part with the picture repeated over it */
		cairo_save( cr );
		rrect( cr, xs, y_slide, ws, SLIDE_H, 6 );
		cairo_clip_preserve( cr );
		cairo_set_source_rgba( cr, 0.1, 0.05, 0.14, 1 );
		cairo_fill_preserve( cr );
		if( b->thumb )
		{
			gdouble sc = (gdouble)SLIDE_H / gdk_pixbuf_get_height( b->thumb );
			cairo_matrix_t mt;
			cairo_pattern_t *pt;

			gdk_cairo_set_source_pixbuf( cr, b->thumb, 0, 0 );
			pt = cairo_get_source( cr );
			cairo_pattern_set_extend( pt, CAIRO_EXTEND_REPEAT );
			cairo_matrix_init_translate( &mt, -xs, -y_slide );
			cairo_matrix_scale( &mt, 1 / sc, 1 / sc );
			/* keep the picture pinned to the block: pattern space = user space moved */
			cairo_matrix_init( &mt, 1 / sc, 0, 0, 1 / sc, -xs / sc, -y_slide / sc );
			cairo_pattern_set_matrix( pt, &mt );
			cairo_pattern_set_filter( pt, CAIRO_FILTER_GOOD );
			cairo_fill_preserve( cr );
		}
		/* soft shade for readability */
		{
			cairo_pattern_t *g = cairo_pattern_create_linear( 0, y_slide, 0, y_slide + SLIDE_H );
			cairo_pattern_add_color_stop_rgba( g, 0, 0, 0, 0, 0.45 );
			cairo_pattern_add_color_stop_rgba( g, 0.45, 0, 0, 0, 0.05 );
			cairo_pattern_add_color_stop_rgba( g, 1, 0, 0, 0, 0.55 );
			cairo_set_source( cr, g );
			cairo_fill( cr );
			cairo_pattern_destroy( g );
		}
		cairo_restore( cr );

		/* chips */
		{
			gdouble cx = xs + 5;
			gchar   num[16];

			g_snprintf( num, sizeof( num ), "%d", b->index + 1 );
			text_at( cr, num, xs + 6, y_slide + 3, 12, ws - 10, 1, 1, 1, 1, TRUE );
			if( ws > 60 )
			{
				gdouble cy = y_slide + SLIDE_H - 17;
				const gchar *names[5] = { NULL, NULL, NULL, NULL, NULL };
				gint nn = 0, k;
				gchar *dur, *fxl = img_video_fx_label( b->s );

				if( b->s->no_points > 0 ) names[nn++] = _("Motion");
				if( b->s->video_path ) names[nn++] = _("Clip");
				if( fxl ) names[nn++] = fxl;
				if( b->s->blur_level > 0 ) names[nn++] = _("Blur");
				for( k = 0; k < nn; k++ )
				{
					gdouble cw = g_utf8_strlen( names[k], -1 ) * 6 + 10;
					if( cx + cw > xs + ws - 4 )
						break;
					cairo_set_source_rgba( cr, 0.80, 0.30, 0.90, 0.92 );
					rrect( cr, cx, cy, cw, 13, 6 );
					cairo_fill( cr );
					text_at( cr, names[k], cx + 5, cy + 1, 10, cw, 1, 1, 1, 1, TRUE );
					cx += cw + 4;
				}
				dur = g_strdup_printf( "%.1fs", b->d_still );
				text_at( cr, dur, xs + ws - 44, y_slide + 3, 11, 40, 1, 1, 1, 0.95, FALSE );
				g_free( dur );
				g_free( fxl );
			}
		}

		/* outline */
		if( b->selected || cur )
		{
			cairo_set_source_rgba( cr, 0.95, 0.55, 1.0, cur ? 1.0 : 0.8 );
			cairo_set_line_width( cr, cur ? 2.5 : 1.8 );
			rrect( cr, xs + 1, y_slide + 1, ws - 2, SLIDE_H - 2, 6 );
			cairo_stroke( cr );
		}
		/* resize handle */
		cairo_set_source_rgba( cr, 1, 1, 1, 0.85 );
		rrect( cr, xs + ws - 4, y_slide + SLIDE_H / 2 - 9, 3, 18, 1.5 );
		cairo_fill( cr );

		if( drag_kind == D_MOVE && drag_moved && (gint)i == drag_index )
		{
			cairo_pop_group_to_source( cr );
			cairo_paint_with_alpha( cr, 0.35 );
		}

		/* sound of clips */
		if( b->s->video_path && b->s->video_has_audio && b->s->video_keep_audio )
		{
			cairo_set_source_rgba( cr, 0.20, 0.80, 0.75, G->tl_mute_clips ? 0.25 : 0.85 );
			rrect( cr, xs, y_clip, ws, CLIP_H, 4 );
			cairo_fill( cr );
			if( ws > 70 )
				text_at( cr, _("Clip sound"), xs + 5, y_clip + 2, 10, ws - 8, 0.02, 0.15, 0.15, 1, TRUE );
		}
	}

	/* titles: layers on T1 and T2 */
	{
		gint li, sel = img_layer_selected();
		for( li = 0; li < img_layers_count(); li++ )
		{
			ImgLayer *l = img_layer_nth( li );
			gboolean  cap = l->s->tpl_id == IMG_TPL_CLIP_CAPTION, on = ( li == sel || li == drag_layer );
			gdouble   xa = PAD_L + l->start * pps, wa = MAX( 6, l->dur * pps - 1 ), yl = y_of_lane( l->lane );

			rrect( cr, xa, yl, wa, TITLE_H, 4 );
			if( cap )
				cairo_set_source_rgba( cr, 0.45, 0.80, 0.95, on ? 1 : 0.85 );
			else
				cairo_set_source_rgba( cr, 0.98, 0.72, 0.18, on ? 1 : 0.85 );
			cairo_fill( cr );
			if( on )
			{
				cairo_set_source_rgba( cr, 0.12, 0.05, 0.2, 0.95 );
				cairo_set_line_width( cr, 2 );
				rrect( cr, xa + 1, yl + 1, MAX( 5, wa - 2 ), TITLE_H - 2, 4 );
				cairo_stroke( cr );
			}
			cairo_set_source_rgba( cr, 0.25, 0.14, 0, 0.9 );
			cairo_rectangle( cr, xa + wa - 3, yl + 4, 1.5, TITLE_H - 8 );
			cairo_rectangle( cr, xa + 1.5, yl + 4, 1.5, TITLE_H - 8 );
			cairo_fill( cr );
			if( wa > 30 )
			{
				gchar *lab = g_strdup_printf( "%s%s", cap ? "▤ " : "T ", img_layer_label( l ) );
				text_at( cr, lab, xa + 7, yl + 1, 10, wa - 14, 0.2, 0.12, 0, 1, TRUE );
				g_free( lab );
			}
		}
		if( ! img_layers_count() && total > 0 )
			text_at( cr, _("Titles: right-click here (or pick a template in the side panel) to add one"),
					 PAD_L + 6, y_title + 1, 10, MIN( w - PAD_L - 12, 520 ), fg.red, fg.green, fg.blue, 0.45, FALSE );
	}

	/* music */
	{
		GArray *tr = img_music_tracks( G );
		gdouble at = 0;
		guint   ti;
		gint   *lanes = lanes_of( tr );

		for( ti = 0; ti < tr->len; ti++ )
		{
			gdouble ym = y_music + lanes[ti] * MUSIC_STEP;
			MusicTrack *t = &g_array_index( tr, MusicTrack, ti );
			gdouble x = PAD_L + t->start * pps, wd = t->dur * pps;
			gint np = 0;
			const gfloat *pk = img_music_peaks( t->path, &np );

			at = MAX( at, t->start + t->dur );
			cairo_save( cr );
			rrect( cr, x, ym, MAX( 4, wd - 1 ), MUSIC_H, 6 );
			cairo_clip_preserve( cr );
			cairo_set_source_rgba( cr, 0.88, 0.25, 0.82, 0.85 );
			cairo_fill( cr );
			cairo_set_source_rgba( cr, 1, 1, 1, 0.45 );
			{
				gdouble xx; gint k = 0;
				for( xx = x + 2; xx < x + wd - 2; xx += 3, k++ )
				{
					gdouble hh = 3;
					if( pk )
					{
						gint a = (gint)( ( t->in + ( xx - x ) / pps ) * 10 ), b = (gint)( ( t->in + ( xx + 3 - x ) / pps ) * 10 ), q;
						gfloat mxv = 0;
						if( b <= a ) b = a + 1;
						for( q = a; q < b && q < np; q++ )
							if( pk[q] > mxv ) mxv = pk[q];
						hh = 3 + ( MUSIC_H - 8 ) * mxv;
					}
					else
						hh = 4 + 6 * fabs( sin( k * 0.7 ) * cos( k * 0.23 + 1 ) );
					cairo_rectangle( cr, xx, ym + MUSIC_H / 2 - hh / 2, 2, hh );
				}
				cairo_fill( cr );
			}
			/* fades */
			if( t->fin > 0.01 )
			{
				cairo_pattern_t *g = cairo_pattern_create_linear( x, 0, x + t->fin * pps, 0 );
				cairo_pattern_add_color_stop_rgba( g, 0, 0.07, 0.02, 0.10, 0.8 );
				cairo_pattern_add_color_stop_rgba( g, 1, 0.07, 0.02, 0.10, 0 );
				cairo_set_source( cr, g );
				cairo_rectangle( cr, x, ym, t->fin * pps, MUSIC_H );
				cairo_fill( cr );
				cairo_pattern_destroy( g );
			}
			if( t->fout > 0.01 )
			{
				gdouble fx = x + wd - t->fout * pps;
				cairo_pattern_t *g = cairo_pattern_create_linear( fx, 0, fx + t->fout * pps, 0 );
				cairo_pattern_add_color_stop_rgba( g, 0, 0.07, 0.02, 0.10, 0 );
				cairo_pattern_add_color_stop_rgba( g, 1, 0.07, 0.02, 0.10, 0.8 );
				cairo_set_source( cr, g );
				cairo_rectangle( cr, fx, ym, t->fout * pps, MUSIC_H );
				cairo_fill( cr );
				cairo_pattern_destroy( g );
			}
			cairo_restore( cr );
			if( (gint)ti == sel_track )
			{
				cairo_set_source_rgba( cr, 0.3, 0.95, 1, 1 );
				cairo_set_line_width( cr, 2 );
				rrect( cr, x + 1, ym + 1, MAX( 4, wd - 3 ), MUSIC_H - 2, 6 );
				cairo_stroke( cr );
			}
			else if( t->manual )
			{
				cairo_set_source_rgba( cr, 1, 1, 1, 0.9 );
				cairo_set_line_width( cr, 1.2 );
				rrect( cr, x + 0.5, ym + 0.5, MAX( 4, wd - 2 ), MUSIC_H - 1, 6 );
				cairo_stroke( cr );
			}
			if( t->name )
			{
				gchar *nm = ( fabs( t->vol ) > 0.05 || t->norm || t->fx ) ? g_strconcat( t->name, "  [FX]", NULL ) : g_strdup( t->name );
				text_at( cr, nm, x + 16, ym + 5, 11, MAX( 10, wd - 40 ), 1, 1, 1, 1, TRUE );
				g_free( nm );
			}
			/* fade handles */
			cairo_set_source_rgba( cr, 1, 1, 1, 1 );
			cairo_arc( cr, x + t->fin * pps + 5, ym + 5, 4, 0, 2 * G_PI );
			cairo_fill( cr );
			cairo_arc( cr, x + wd - t->fout * pps - 6, ym + 5, 4, 0, 2 * G_PI );
			cairo_fill( cr );
		}
		if( at <= 0 )
			text_at( cr, _("No music: use \"Add music\""), PAD_L + 6, y_music + 6, 11, 300, fg.red, fg.green, fg.blue, 0.5, FALSE );
		/* music after the end of the video is not used */
		if( at > total + 0.01 )
		{
			gdouble xe = PAD_L + total * pps;
			cairo_set_source_rgba( cr, 0.08, 0.03, 0.12, 0.55 );
			cairo_rectangle( cr, xe, y_music - 1, PAD_L + at * pps - xe, ( MUSIC_LANES - 1 ) * MUSIC_STEP + MUSIC_H + 2 );
			cairo_fill( cr );
		}
		/* muted lanes (track headers) are dimmed */
		{
			gint ln;
			for( ln = 0; ln < MUSIC_LANES; ln++ )
				if( G->tl_mute_lanes & ( 1 << ln ) )
				{
					cairo_set_source_rgba( cr, 0.08, 0.03, 0.12, 0.62 );
					cairo_rectangle( cr, 4, y_music + ln * MUSIC_STEP - 1, w - 8, MUSIC_H + 2 );
					cairo_fill( cr );
				}
		}
		g_free( lanes );
		img_music_tracks_free( tr );
		if( drag_kind >= D_MSTART && drag_kind <= D_MFOUT && drag_moved )
		{
			/* nothing extra: the track itself follows the pointer */
		}
	}

	/* drop marker while moving a slide */
	if( drag_kind == D_MOVE && drag_moved && drop_t >= 0 )
	{
		cairo_set_source_rgba( cr, 0.35, 0.95, 0.85, 1 );
		cairo_rectangle( cr, PAD_L + drop_t * pps - 1.5, y_slide - 4, 3, SLIDE_H + 8 );
		cairo_fill( cr );
	}

	/* selected range */
	if( rng_a >= 0 && rng_b > rng_a )
	{
		gdouble xa = PAD_L + rng_a * pps, xb = PAD_L + rng_b * pps;
		gchar   lab[48];

		cairo_set_source_rgba( cr, 0.3, 0.95, 1, 0.16 );
		cairo_rectangle( cr, xa, y_ruler, xb - xa, h - y_ruler - 4 );
		cairo_fill( cr );
		cairo_set_source_rgba( cr, 0.3, 0.95, 1, 0.9 );
		cairo_rectangle( cr, xa - 0.5, y_ruler, 1.5, h - y_ruler - 4 );
		cairo_rectangle( cr, xb - 0.5, y_ruler, 1.5, h - y_ruler - 4 );
		cairo_fill( cr );
		g_snprintf( lab, sizeof lab, "%.1f s", rng_b - rng_a );
		text_at( cr, lab, xa + 4, y_ruler + 22, 10, 60, 0.3, 0.95, 1, 1, TRUE );
	}

	/* marked time (click on the ruler) */
	if( cursor_t >= 0 )
	{
		gdouble x = PAD_L + cursor_t * pps;
		gchar   lab[32];

		cairo_set_source_rgba( cr, 0.3, 0.95, 1, 0.95 );
		cairo_rectangle( cr, x - 0.5, y_ruler, 1.5, h - y_ruler - 4 );
		cairo_fill( cr );
		cairo_move_to( cr, x - 5, y_ruler );
		cairo_line_to( cr, x + 5, y_ruler );
		cairo_line_to( cr, x, y_ruler + 8 );
		cairo_close_path( cr );
		cairo_fill( cr );
		g_snprintf( lab, sizeof lab, "%d:%04.1f", (gint)cursor_t / 60, cursor_t - 60 * ( (gint)cursor_t / 60 ) );
		text_at( cr, lab, x + 7, y_ruler + 10, 10, 60, 0.3, 0.95, 1, 1, TRUE );
	}

	draw_tool_overlays( cr, w, h, blocks, total );

	/* files dragged over the timeline: where they would go */
	if( drop_x >= 0 )
	{
		gdouble yl = drop_row >= ROW_MUSIC0 && IS_MUSIC_ROW( drop_row ) ?
					 y_of_music() + ( drop_row - ROW_MUSIC0 ) * MUSIC_STEP : y_of_slides();
		gdouble hl = drop_row >= ROW_MUSIC0 && IS_MUSIC_ROW( drop_row ) ? MUSIC_H : SLIDE_H;

		cairo_set_source_rgba( cr, 0.15, 0.75, 1.0, 1 );
		cairo_rectangle( cr, drop_x - 1.5, yl - 4, 3, hl + 8 );
		cairo_fill( cr );
	}

	/* playhead */
	ph = with_playhead ? playhead( blocks ) : -1;
	if( ph >= 0 )
	{
		gdouble x = PAD_L + ph * pps;
		cairo_set_source_rgba( cr, 1, 0.9, 0.2, 1 );
		cairo_rectangle( cr, x - 1, y_ruler, 2, h - y_ruler - 4 );
		cairo_fill( cr );
		cairo_move_to( cr, x - 6, y_ruler );
		cairo_line_to( cr, x + 6, y_ruler );
		cairo_line_to( cr, x, y_ruler + 9 );
		cairo_close_path( cr );
		cairo_fill( cr );
		/* keep it in view */
		{
			GtkAdjustment *adj = gtk_scrolled_window_get_hadjustment( GTK_SCROLLED_WINDOW( tl_scroll ) );
			gdouble v = gtk_adjustment_get_value( adj ), ps = gtk_adjustment_get_page_size( adj );
			if( x > v + ps - 40 || x < v )
				gtk_adjustment_set_value( adj, MAX( 0, x - 60 ) );
		}
	}
	g_array_free( blocks, TRUE );
}

/* ---- files dropped on the timeline ---------------------------------------- */

/* slide index before which pictures dropped at time @t go (-1 = at the end),
 * and the x of that edit point */
static gint
drop_slide_index( gdouble t, gdouble *x )
{
	gdouble total;
	GArray *bl = blocks_build( &total );
	gint    i, idx = -1;

	*x = PAD_L + total * pps;
	for( i = 0; i < (gint)bl->len; i++ )
	{
		Block *b = &g_array_index( bl, Block, i );
		gdouble end = b->t_still + b->d_still;

		if( t < ( b->t_trans + end ) / 2.0 )
		{
			idx = b->index;
			*x = PAD_L + b->t_trans * pps;
			break;
		}
	}
	g_array_free( bl, TRUE );
	return( idx );
}

static GdkDragAction
tl_drop_motion( GtkDropTarget *t, gdouble x, gdouble y, gpointer d )
{
	gint    row = row_at( y );
	gdouble tm = MAX( 0, ( x - PAD_L ) / pps );
	(void)t; (void)d;

	if( IS_MUSIC_ROW( row ) )
		drop_x = PAD_L + tm * pps;
	else
		drop_slide_index( tm, &drop_x );
	drop_row = row;
	gtk_widget_queue_draw( tl_area );
	return( GDK_ACTION_COPY );
}

static void
tl_drop_leave( GtkDropTarget *t, gpointer d )
{
	(void)t; (void)d;
	drop_x = -1;
	drop_row = -1;
	if( tl_area )
		gtk_widget_queue_draw( tl_area );
}

static gboolean
tl_drop( GtkDropTarget *t, const GValue *v, gdouble x, gdouble y, gpointer d )
{
	GSList *l, *paths = NULL;
	gint    row = row_at( y ), lane = -1, idx;
	gdouble tm = MAX( 0, ( x - PAD_L ) / pps ), ex;

	tl_drop_leave( t, d );
	if( ! G || ! G_VALUE_HOLDS( v, GDK_TYPE_FILE_LIST ) )
		return( FALSE );
	for( l = gdk_file_list_get_files( g_value_get_boxed( v ) ); l; l = l->next )
	{
		gchar *p = g_file_get_path( l->data );
		if( p )
			paths = g_slist_append( paths, p );
	}
	if( ! paths )
		return( FALSE );
	if( IS_MUSIC_ROW( row ) )
	{
		lane = row - ROW_MUSIC0;
		if( row_locked( row ) )
		{
			gtk_label_set_text( GTK_LABEL( tl_hint ), _("This music track is locked") );
			g_slist_free_full( paths, g_free );
			return( FALSE );
		}
	}
	if( row_locked( ROW_SLIDES ) )
	{
		GSList *k;
		for( k = paths; k; k = k->next )
			if( img_media_kind( k->data ) != MEDIA_AUDIO )
			{
				gtk_label_set_text( GTK_LABEL( tl_hint ), _("The V1 track is locked") );
				g_slist_free_full( paths, g_free );
				return( FALSE );
			}
	}
	idx = drop_slide_index( tm, &ex );
	/* snap the music start to edit points, as when it is dragged */
	if( snap_on )
	{
		gdouble st = snap_time( tm, -1, TRUE );
		if( snap_line >= 0 )
			tm = st;
		snap_line = -1;
	}
	img_media_place( G, paths, idx, lane, tm );
	return( TRUE );
}

/* ---- interaction ---------------------------------------------------------- */

static Block *
hit( GArray *blocks, gdouble x, gdouble y, gint *zone )
{
	guint i;
	gdouble y0 = TOP_PAD + RULER_H + GAP;

	*zone = 0;
	if( y < y0 - 3 || y > y0 + SLIDE_H + 3 )
		return( NULL );
	for( i = 0; i < blocks->len; i++ )
	{
		Block *b = &g_array_index( blocks, Block, i );
		gdouble xt = PAD_L + b->t_trans * pps, xs = PAD_L + b->t_still * pps;
		gdouble ws = MAX( 6, b->d_still * pps ), wt = b->d_trans * pps;

		if( wt > 0 && fabs( x - ( xt + wt ) ) <= EDGE && x < xs + 2 )
		{ *zone = 2; return( b ); }       /* transition edge */
		if( fabs( x - ( xs + ws ) ) <= EDGE )
		{ *zone = 1; return( b ); }       /* still edge */
		if( x >= xt && x <= xs + ws )
		{ *zone = x < xs ? 4 : 3; return( b ); }   /* 3 body, 4 transition body */
	}
	return( NULL );
}

/* ---- marking a time, cutting, deleting ------------------------------------- */

static void
tl_message( const gchar *t )
{
	if( tl_hint )
		gtk_label_set_text( GTK_LABEL( tl_hint ), t );
}

/* Marks time @t and selects the slide that is on screen at that moment. */
static void music_pin_lanes( void );
static gdouble seek_grid = 20;   /* the mouse marks on a 0.05 s grid; keys and tools use 0.01 s */

static void
seek_to( gdouble t )
{
	gdouble total;
	GArray *bl = blocks_build( &total );
	guint   i;
	gint    pick = -1;

	t = CLAMP( floor( t * seek_grid + 0.5 ) / seek_grid, 0, MAX( 0, total ) );
	cursor_t = t;
	for( i = 0; i < bl->len; i++ )
		if( g_array_index( bl, Block, i ).t_trans <= t + 1e-6 )
			pick = (gint)i;
	if( pick >= 0 && ! g_array_index( bl, Block, pick ).selected && ! G->preview_is_running )
		img_select_nth_slide( G, pick );
	g_array_free( bl, TRUE );
	gtk_widget_queue_draw( tl_area );
}

gdouble
img_timeline_cursor( void )
{
	return( cursor_t );
}

/* Where the preview is now (or the marked time when it is not playing) */
gdouble
img_timeline_now( void )
{
	gdouble total, t;
	GArray *bl;

	if( ! G )
		return( -1 );
	bl = blocks_build( &total );
	t = playhead( bl );
	g_array_free( bl, TRUE );
	return( t >= 0 ? t : cursor_t );
}

/* Pause: the marked time becomes @t, so Play goes on from there; at the
 * very end it goes back to the start, as in Kdenlive */
void
img_timeline_park( gdouble t )
{
	gdouble total, g = seek_grid;
	GArray *bl;

	if( ! G || t < 0 )
		return;
	bl = blocks_build( &total );
	g_array_free( bl, TRUE );
	if( t >= total - 0.25 )
		t = 0;
	seek_grid = 100;
	seek_to( t );
	seek_grid = g;
	pv_clock_t = -2;
}

/* J and L when the preview is stopped: move the marked time */
void
img_timeline_nudge( gdouble dt )
{
	gdouble g = seek_grid;

	if( ! G || G->preview_is_running )
		return;
	seek_grid = 100;
	seek_to( MAX( 0, ( cursor_t >= 0 ? cursor_t : 0 ) + dt ) );
	seek_grid = g;
}

gdouble
img_timeline_seek_for( img_window_struct *img, slide_struct *slide )
{
	gdouble t0, still;

	if( cursor_t < 0 || ! slide )
		return( 0 );
	/* counted from the start of the slide's transition */
	t0 = img_slide_start_time( img, slide );
	still = t0 + ( slide->render ? slide->speed : 0 );
	if( cursor_t <= t0 + 0.02 || cursor_t >= still + slide->duration - 0.2 )
		return( 0 );
	return( cursor_t - t0 );
}

static gboolean
split_at( gdouble tcut )
{
	gdouble total;
	GArray *bl;
	guint   i;
	gboolean done = FALSE;

	/* a selected music track that covers the mark */
	if( sel_track >= 0 && ! track_locked( sel_track ) )
	{
		GArray *tr = img_music_tracks( G );

		if( sel_track < (gint)tr->len )
		{
			MusicTrack *t = &g_array_index( tr, MusicTrack, sel_track );

			if( tcut > t->start + 0.3 && tcut < t->start + t->dur - 0.3 )
				done = img_music_split( G, sel_track, tcut - t->start );
		}
		img_music_tracks_free( tr );
		if( done )
		{
			tl_message( _("Music cut in two. Drag, trim or delete (Delete key) each part.") );
			gtk_widget_queue_draw( tl_area );
			return( TRUE );
		}
	}
	/* a video clip under the mark */
	bl = blocks_build( &total );
	for( i = 0; i < bl->len && ! done; i++ )
	{
		Block *b = &g_array_index( bl, Block, i );

		if( b->s->video_path && ! row_locked( ROW_SLIDES ) && tcut > b->t_still + 0.5 && tcut < b->t_still + b->d_still - 0.5 )
		{
			slide_struct *s = b->s;
			gdouble at = tcut - b->t_still;

			img_select_nth_slide( G, b->index );
			done = img_video_split_at( G, s, at );
		}
	}
	g_array_free( bl, TRUE );
	if( done )
	{
		tl_message( _("Clip cut in two slides. Drag, trim or delete each part.") );
		return( TRUE );
	}
	/* a music track under the mark, if there is only one */
	{
		GArray *tr = img_music_tracks( G );
		gint hit_i = -1, n = 0;

		for( i = 0; i < tr->len; i++ )
		{
			MusicTrack *t = &g_array_index( tr, MusicTrack, i );

			if( tcut > t->start + 0.3 && tcut < t->start + t->dur - 0.3 && ! track_locked( (gint)i ) )
			{
				hit_i = (gint)i;
				n++;
			}
		}
		if( n == 1 )
		{
			MusicTrack *t = &g_array_index( tr, MusicTrack, hit_i );
			done = img_music_split( G, hit_i, tcut - t->start );
			if( done )
				sel_track = hit_i;
		}
		img_music_tracks_free( tr );
	}
	tl_message( done ? _("Music cut in two. Drag, trim or delete (Delete key) each part.")
					 : _("Nothing to cut at the marked time (only video clips and music can be cut).") );
	return( done );
}

static gboolean
split_now( void )
{
	gboolean ok;

	if( rng_a >= 0 && rng_b > rng_a )
	{
		/* a selected range: cut at both ends (end first so the start keeps its place) */
		gint keep = sel_track;
		gboolean b_ok = split_at( rng_b );
		gboolean a_ok;

		sel_track = keep;
		a_ok = split_at( rng_a );
		sel_track = keep;

		if( a_ok || b_ok )
			tl_message( _("Cut at both ends of the selection. Press Delete to remove the selected part.") );
		return( a_ok || b_ok );
	}
	if( cursor_t < 0 )
	{
		tl_message( _("Click the ruler (or a slide) to mark where to cut, then press Split.") );
		return( FALSE );
	}
	ok = split_at( cursor_t );
	return( ok );
}

/* Removes [rng_a, rng_b] from the selected music track, a video clip or the only
 * music track that covers it; what is on both sides stays where it was. */
static gboolean
delete_range( void )
{
	gdouble a = rng_a, b = rng_b, total;
	GArray *tr, *bl;
	gint    idx = -1;
	guint   i;
	gboolean done = FALSE, music_sel;

	/* music: selected track if it overlaps the range, else the only one that does */
	tr = img_music_tracks( G );
	if( sel_track >= 0 && sel_track < (gint)tr->len )
	{
		MusicTrack *t = &g_array_index( tr, MusicTrack, sel_track );
		if( t->start < b && t->start + t->dur > a )
			idx = sel_track;
	}
	if( idx >= 0 && track_locked( idx ) )
		idx = -1;
	music_sel = ( idx >= 0 );
	if( idx < 0 )
	{
		gint n = 0, last = -1;
		for( i = 0; i < tr->len; i++ )
		{
			MusicTrack *t = &g_array_index( tr, MusicTrack, i );
			if( t->start < b && t->start + t->dur > a && ! track_locked( (gint)i ) )
			{
				last = (gint)i;
				n++;
			}
		}
		if( n == 1 )
			idx = last;
	}
	/* a video clip that holds the whole range wins over unselected music */
	bl = blocks_build( &total );
	for( i = 0; i < bl->len && ! music_sel && ! row_locked( ROW_SLIDES ); i++ )
	{
		Block *bk = &g_array_index( bl, Block, i );
		if( bk->s->video_path && a >= bk->t_still - 0.05 && b <= bk->t_still + bk->d_still + 0.05 )
		{
			idx = -2;
			break;
		}
	}
	g_array_free( bl, TRUE );

	if( idx >= 0 )
	{
		MusicTrack t = g_array_index( tr, MusicTrack, idx );
		gdouble ta = MAX( a, t.start ), tb = MIN( b, t.start + t.dur );
		gint    mid = idx;

		img_music_tracks_free( tr );
		if( tb - ta < 0.05 )
			return( FALSE );
		if( tb < t.start + t.dur - 0.05 )
			img_music_split( G, idx, tb - t.start );
		if( ta > t.start + 0.05 )
		{
			img_music_split( G, idx, ta - t.start );
			mid = idx + 1;
		}
		img_music_remove( G, mid );
		sel_track = -1;
		done = TRUE;
	}
	else
	{
		img_music_tracks_free( tr );
		if( idx == -2 )
		{
			/* video: cut at the end, then at the start, then delete the slide in between */
			split_at( b );
			split_at( a );
			bl = blocks_build( &total );
			for( i = 0; i < bl->len; i++ )
			{
				Block *bk = &g_array_index( bl, Block, i );
				if( bk->s->video_path && fabs( bk->t_still - a ) < 0.15 )
				{
					img_select_nth_slide( G, bk->index );
					img_delete_selected_slides( NULL, G );
					done = TRUE;
					break;
				}
			}
			g_array_free( bl, TRUE );
		}
	}
	return( done );
}

static void
delete_now( void )
{
	if( rng_a >= 0 && rng_b > rng_a )
	{
		if( delete_range() )
		{
			rng_a = rng_b = -1;
			cursor_t = -1;
			tl_message( _("Selection removed. Drag the parts to close the gap if you want.") );
			gtk_widget_set_sensitive( tl_del_btn, FALSE );
			gtk_widget_queue_draw( tl_area );
			return;
		}
		tl_message( _("Select a music track or a video clip first, then Delete.") );
		return;
	}
	if( last_pick == 2 && img_layer_selected() >= 0 )
	{
		ImgLayer *l = img_layer_nth( img_layer_selected() );
		if( row_locked( l->lane ? ROW_TITLE2 : ROW_TITLE ) )
		{
			tl_message( _("This row is locked (padlock on the left).") );
			return;
		}
		img_layer_remove( G, img_layer_selected() );
		last_pick = 0;
		tl_message( _("Title removed.") );
		gtk_widget_queue_draw( tl_area );
		return;
	}
	if( sel_track >= 0 && track_locked( sel_track ) )
	{
		tl_message( _("This row is locked (padlock on the left).") );
		return;
	}
	if( sel_track >= 0 )
	{
		music_pin_lanes();
		img_music_remove( G, sel_track );
		sel_track = -1;
		gtk_widget_set_sensitive( tl_del_btn, FALSE );
		gtk_widget_queue_draw( tl_area );
		return;
	}
	if( row_locked( ROW_SLIDES ) )
	{
		tl_message( _("This row is locked (padlock on the left).") );
		return;
	}
	img_delete_selected_slides( NULL, G );
	gtk_widget_queue_draw( tl_area );
}

/* ---- Kdenlive tools: actions ----------------------------------------------- */

static const gchar *
tool_hint( gint t )
{
	switch( t )
	{
		case TOOL_RANGE:
			return( _("Range: drag over any row to select a part, then Split, Delete (lift) or Shift+X (extract).") );
		case TOOL_RAZOR:
			return( _("Razor (X): click a video clip or a music track to cut it there. Shift+click cuts every row at that time.") );
		case TOOL_SPACER:
			return( _("Spacer (M): drag to push all the music after the pointer later or earlier. Ctrl: only that music row.") );
		case TOOL_RIPPLE:
			return( _("Ripple: drag an edge; everything after it on the same row (music too, for slides) follows.") );
		case TOOL_ROLL:
			return( _("Roll: drag the cut between two slides or two touching music parts; the total length stays the same.") );
		case TOOL_SLIP:
			return( _("Slip: drag a video clip or a music part to choose which part of the file plays, keeping its place and length.") );
		default:
			return( _("Click the ruler to mark a time; drag on it to select a part. Split cuts, Delete removes.") );
	}
}

static gboolean tool_busy = FALSE;

static void
set_tool( gint t )
{
	if( t < 0 || t >= TOOL_N )
		t = TOOL_SELECT;
	tool = t;
	sel_tool = ( t == TOOL_RANGE );
	if( tl_tool_dd && (gint)gtk_drop_down_get_selected( GTK_DROP_DOWN( tl_tool_dd ) ) != t )
	{
		tool_busy = TRUE;
		gtk_drop_down_set_selected( GTK_DROP_DOWN( tl_tool_dd ), t );
		tool_busy = FALSE;
	}
	tl_message( tool_hint( t ) );
	if( tl_area )
	{
		gtk_widget_set_cursor_from_name( tl_area, t == TOOL_RAZOR ? "crosshair" : ( t == TOOL_SPACER ? "col-resize" : "default" ) );
		gtk_widget_queue_draw( tl_area );
	}
	if( tl_head )
		gtk_widget_queue_draw( tl_head );
}

static void
tool_dd_changed( GObject *o, GParamSpec *ps, gpointer d )
{
	(void)ps; (void)d;
	if( ! tool_busy )
		set_tool( (gint)gtk_drop_down_get_selected( GTK_DROP_DOWN( o ) ) );
	if( tl_area )
		gtk_widget_grab_focus( tl_area );
}

/* Shows the new duration of the current slide without applying it again */
static void
sync_duration_spin( void )
{
	if( ! G->current_slide || ! G->duration )
		return;
	g_signal_handlers_block_by_func( G->duration, (gpointer)img_spinbutton_value_changed, G );
	gtk_spin_button_set_value( GTK_SPIN_BUTTON( G->duration ), G->current_slide->duration );
	g_signal_handlers_unblock_by_func( G->duration, (gpointer)img_spinbutton_value_changed, G );
}

/* Keeps every music track on the row it shows now (A2, A3, A4), so cutting,
 * deleting or muting never makes music jump to another row. */
static void
music_pin_lanes( void )
{
	GArray *tr = img_music_tracks( G );
	gint   *ln = lanes_of( tr );
	guint   i;

	for( i = 0; i < tr->len; i++ )
		if( g_array_index( tr, MusicTrack, i ).lane_pin != ln[i] + 1 )
			img_music_set_lane( G, (gint)i, ln[i] );
	g_free( ln );
	img_music_tracks_free( tr );
}

/* Gives every music track a fixed start (where it is now), so moving one does
 * not drag the automatic ones after it. */
static void
music_freeze( void )
{
	GArray *tr;
	guint   i;

	music_pin_lanes();
	tr = img_music_tracks( G );

	for( i = 0; i < tr->len; i++ )
	{
		MusicTrack *t = &g_array_index( tr, MusicTrack, i );
		if( ! t->manual )
			img_music_set_track( G, (gint)i, TRUE, t->start, t->fin, t->fout );
	}
	img_music_tracks_free( tr );
}

/* Music tracks starting at or after @t0 (only lane @only_lane if >= 0, never
 * track @exclude nor locked lanes) are remembered in mv_idx / mv_start, and
 * mv_min is how far left they can go before touching what stays. */
static void
movers_collect( gdouble t0, gint only_lane, gint exclude )
{
	GArray *tr = img_music_tracks( G );
	gint   *ln = lanes_of( tr );
	gdouble first = G_MAXDOUBLE, barrier = 0;
	guint   i;

	if( ! mv_idx )
	{
		mv_idx = g_array_new( FALSE, FALSE, sizeof( gint ) );
		mv_start = g_array_new( FALSE, FALSE, sizeof( gdouble ) );
	}
	g_array_set_size( mv_idx, 0 );
	g_array_set_size( mv_start, 0 );
	for( i = 0; i < tr->len; i++ )
	{
		MusicTrack *t = &g_array_index( tr, MusicTrack, i );
		gint ii = (gint)i;

		if( ii == exclude || row_locked( ROW_MUSIC0 + ln[i] ) || ( only_lane >= 0 && ln[i] != only_lane ) )
			continue;
		if( t->start >= t0 - 0.01 )
		{
			g_array_append_val( mv_idx, ii );
			g_array_append_val( mv_start, t->start );
			first = MIN( first, t->start );
		}
		else
			barrier = MAX( barrier, t->start + t->dur );
	}
	mv_min = mv_idx->len ? MAX( 0, first - barrier ) : 0;
	g_free( ln );
	img_music_tracks_free( tr );
}

static gdouble r100( gdouble v );

static void
movers_apply( gdouble dt )
{
	GArray *tr = img_music_tracks( G );
	guint   k;

	for( k = 0; mv_idx && k < mv_idx->len; k++ )
	{
		gint i = g_array_index( mv_idx, gint, k );
		if( i < (gint)tr->len )
		{
			MusicTrack *t = &g_array_index( tr, MusicTrack, i );
			gdouble ns = MAX( 0, floor( ( g_array_index( mv_start, gdouble, k ) + dt ) * 100 + 0.5 ) / 100 );
			if( fabs( ns - t->start ) > 0.0005 || ! t->manual )
				img_music_set_track( G, i, TRUE, ns, t->fin, t->fout );
		}
	}
	img_music_tracks_free( tr );
}

/* Markers after an edit point follow ripple, spacer and extract, as in Kdenlive */
static GArray *lay_orig = NULL;          /* title starts at drag begin */

static void
markers_follow_begin( gdouble t0 )
{
	guint i;

	/* titles after the edit point follow as well (not on a locked track) */
	if( ! lay_orig )
		lay_orig = g_array_new( FALSE, FALSE, sizeof( gdouble ) );
	g_array_set_size( lay_orig, 0 );
	for( i = 0; i < (guint)img_layers_count(); i++ )
		g_array_append_val( lay_orig, img_layer_nth( (gint)i )->start );

	markers_ensure();
	if( ! mk_orig )
		mk_orig = g_array_new( FALSE, FALSE, sizeof( gdouble ) );
	g_array_set_size( mk_orig, 0 );
	for( i = 0; i < markers->len; i++ )
		g_array_append_val( mk_orig, g_array_index( markers, Marker, i ).t );
	mk_from = t0;
}

static void
markers_follow( gdouble dt )
{
	guint i;

	if( mk_from >= 0 && lay_orig && (gint)lay_orig->len == img_layers_count() )
		for( i = 0; i < lay_orig->len; i++ )
		{
			ImgLayer *l = img_layer_nth( (gint)i );
			gdouble   o = g_array_index( lay_orig, gdouble, i );
			if( o >= mk_from - 0.01 && ! row_locked( l->lane ? ROW_TITLE2 : ROW_TITLE ) )
				l->start = MAX( 0, r100( o + dt ) );
		}
	if( mk_from < 0 || ! mk_orig || mk_orig->len != markers->len )
		return;
	for( i = 0; i < markers->len; i++ )
	{
		gdouble o = g_array_index( mk_orig, gdouble, i );
		if( o >= mk_from - 0.01 )
			g_array_index( markers, Marker, i ).t = MAX( 0, r100( o + dt ) );
	}
}

/* Razor: cuts what is under @t on @row (or every row with @all) */
static void
razor_cut( gdouble t, gint row, gboolean all )
{
	gint     cuts = 0, i;
	gboolean want_music = all || IS_MUSIC_ROW( row );
	gboolean want_title = all || IS_TITLE_ROW( row );
	gboolean want_clip = all || row == ROW_SLIDES || row == ROW_CLIP;

	if( want_music )
	{
		GArray *tr;
		gint   *ln;
		gint    n;

		music_pin_lanes();
		tr = img_music_tracks( G );
		ln = lanes_of( tr );
		n = (gint)tr->len;
		gdouble *st = g_new( gdouble, MAX( 1, n ) ), *du = g_new( gdouble, MAX( 1, n ) );
		gint    *lk = g_new( gint, MAX( 1, n ) );

		for( i = 0; i < n; i++ )
		{
			MusicTrack *m = &g_array_index( tr, MusicTrack, i );
			st[i] = m->start; du[i] = m->dur; lk[i] = ln[i];
		}
		g_free( ln );
		img_music_tracks_free( tr );
		/* from the last track back: a split only moves the indices after it */
		for( i = n - 1; i >= 0; i-- )
		{
			if( row_locked( ROW_MUSIC0 + lk[i] ) || ( ! all && lk[i] != row - ROW_MUSIC0 ) )
				continue;
			if( t > st[i] + 0.3 && t < st[i] + du[i] - 0.3 && img_music_split( G, i, t - st[i] ) )
				cuts++;
		}
		g_free( st ); g_free( du ); g_free( lk );
	}
	if( want_title )
	{
		gint li;
		for( li = img_layers_count() - 1; li >= 0; li-- )
		{
			ImgLayer *l = img_layer_nth( li );
			if( row_locked( l->lane ? ROW_TITLE2 : ROW_TITLE ) || ( ! all && ( l->lane ? ROW_TITLE2 : ROW_TITLE ) != row ) )
				continue;
			if( img_layer_split( G, li, t ) >= 0 )
				cuts++;
		}
	}
	if( want_clip && ! row_locked( ROW_SLIDES ) )
	{
		gdouble total;
		GArray *bl = blocks_build( &total );
		guint   k;

		for( k = 0; k < bl->len; k++ )
		{
			Block *b = &g_array_index( bl, Block, k );
			if( b->s->video_path && t > b->t_still + 0.5 && t < b->t_still + b->d_still - 0.5 )
			{
				img_select_nth_slide( G, b->index );
				if( img_video_split_at( G, b->s, t - b->t_still ) )
					cuts++;
				break;
			}
		}
		g_array_free( bl, TRUE );
	}
	if( cuts )
	{
		gchar *m = g_strdup_printf( ngettext( "Cut %d part at %.2f s.", "Cut %d parts at %.2f s.", cuts ), cuts, t );
		tl_message( m );
		g_free( m );
	}
	else if( ! all && row >= 0 && row_locked( row == ROW_CLIP ? ROW_SLIDES : row ) )
		tl_message( _("This row is locked (padlock on the left).") );
	else
		tl_message( _("Nothing to cut here: only video clips and music can be cut (at least 0.5 s from their ends).") );
	cursor_t = t;
	gtk_widget_queue_draw( tl_area );
}

/* Removes [a, b] from every unlocked row and closes the gap (Kdenlive "extract"):
 * music after the zone moves left, clips lose that part, photos get shorter. */
static void
extract_range( gdouble a, gdouble b )
{
	gdouble len = b - a, before, after, total;
	gint    i, removed_slides = 0;
	GArray *bl;

	if( len < 0.05 )
	{
		tl_message( _("Select a zone first: drag on the ruler, or press I and O.") );
		return;
	}
	bl = blocks_build( &before );
	if( ! row_locked( ROW_SLIDES ) )
	{
		/* last slide first, so the earlier positions stay valid */
		for( i = (gint)bl->len - 1; i >= 0; i-- )
		{
			Block  *bk = &g_array_index( bl, Block, i );
			gdouble s0 = bk->t_still, s1 = bk->t_still + bk->d_still;
			gdouble oa = MAX( a, s0 ), ob = MIN( b, s1 ), ov = ob - oa;

			if( ov < 0.05 )
				continue;
			if( oa <= s0 + 0.05 && ob >= s1 - 0.05 )
			{
				/* the whole slide is inside the zone */
				img_select_nth_slide( G, bk->index );
				img_delete_selected_slides( NULL, G );
				removed_slides++;
			}
			else if( bk->s->video_path )
			{
				if( oa > s0 + 0.05 && ob < s1 - 0.05 )
				{
					/* a part in the middle: cut twice, drop the middle piece */
					if( img_video_split_at( G, bk->s, ob - s0 ) && img_video_split_at( G, bk->s, oa - s0 ) )
					{
						img_select_nth_slide( G, bk->index + 1 );
						img_delete_selected_slides( NULL, G );
					}
				}
				else if( oa <= s0 + 0.05 )
					img_video_set_trim( G, bk->s, img_video_front_start( bk->s, bk->s->video_start, ov ), bk->d_still - ov, TRUE );
				else
					img_video_set_trim( G, bk->s, bk->s->video_start, bk->d_still - ov, FALSE );
			}
			else
				img_slide_apply_duration( G, bk->s, MAX( MIN_STILL, floor( ( bk->d_still - ov ) * 10 + 0.5 ) / 10 ) );
		}
	}
	g_array_free( bl, TRUE );
	bl = blocks_build( &after );
	g_array_free( bl, TRUE );

	/* music: cut the zone out of each track and pull the rest left */
	music_freeze();
	{
		GArray *tr = img_music_tracks( G );
		gint   *ln = lanes_of( tr );
		gint    n = (gint)tr->len;
		MusicTrack *cp = g_new0( MusicTrack, MAX( 1, n ) );
		gint   *lk = g_new( gint, MAX( 1, n ) );

		for( i = 0; i < n; i++ )
		{
			cp[i] = g_array_index( tr, MusicTrack, i );
			lk[i] = ln[i];
		}
		for( i = n - 1; i >= 0; i-- )
		{
			MusicTrack *t = &cp[i];
			gdouble s = t->start, e = t->start + t->dur;

			if( row_locked( ROW_MUSIC0 + lk[i] ) || e <= a + 0.01 )
				continue;
			if( s >= b - 0.01 )
				img_music_set_track( G, i, TRUE, MAX( 0, s - len ), t->fin, t->fout );
			else if( s >= a - 0.01 && e <= b + 0.01 )
				img_music_remove( G, i );
			else if( s >= a - 0.01 )
			{
				/* the zone covers the head of the track */
				img_music_set_cut( G, i, t->in + ( b - s ), e - b );
				img_music_set_track( G, i, TRUE, a, MIN( t->fin, e - b ), MIN( t->fout, e - b ) );
			}
			else if( e <= b + 0.01 )
				img_music_set_cut( G, i, t->in, a - s );            /* covers the tail */
			else if( img_music_split( G, i, b - s ) )
			{
				/* zone in the middle: keep the head, move the tail to a */
				GArray *t2 = img_music_tracks( G );
				MusicTrack *tail = &g_array_index( t2, MusicTrack, i + 1 );
				img_music_set_track( G, i + 1, TRUE, a, tail->fin, tail->fout );
				img_music_tracks_free( t2 );
				img_music_set_cut( G, i, t->in, a - s );
			}
		}
		g_free( cp );
		g_free( lk );
		g_free( ln );
		img_music_tracks_free( tr );
	}
	/* titles: cut the zone out of them and pull the later ones left */
	for( i = img_layers_count() - 1; i >= 0; i-- )
	{
		ImgLayer *l = img_layer_nth( i );
		gdouble   s0 = l->start, e0 = l->start + l->dur;

		if( row_locked( l->lane ? ROW_TITLE2 : ROW_TITLE ) || e0 <= a + 0.01 )
			continue;
		if( s0 >= b - 0.01 )
			l->start = MAX( 0, r100( s0 - len ) );
		else if( s0 >= a - 0.01 && e0 <= b + 0.01 )
			img_layer_remove( G, i );
		else if( s0 >= a - 0.01 )
		{
			l->start = a;
			l->dur = e0 - b;
		}
		else if( e0 <= b + 0.01 )
			l->dur = a - s0;
		else
			l->dur -= len;
	}

	/* markers: those inside the zone go, those after it move left */
	markers_ensure();
	for( i = (gint)markers->len - 1; i >= 0; i-- )
	{
		Marker *mk = &g_array_index( markers, Marker, i );
		if( mk->t > a + 0.01 && mk->t < b - 0.01 )
			marker_remove( i );
		else if( mk->t >= b - 0.01 )
			mk->t = MAX( a, r100( mk->t - len ) );
	}
	rng_a = rng_b = -1;
	zone_keys = FALSE;
	cursor_t = a;
	total = before - after;
	if( ! row_locked( ROW_SLIDES ) && fabs( total - len ) > 0.15 )
		tl_message( _("Zone extracted. Some slides could not get that much shorter (minimum 0.5 s), so music and slides may need a nudge.") );
	else
		tl_message( _("Zone extracted: everything after it moved left.") );
	(void)removed_slides;
	gtk_widget_queue_draw( tl_area );
}

/* Shift+Delete on a music track: remove it and close the gap on its row */
static void
ripple_delete_track( gint idx )
{
	GArray *tr = img_music_tracks( G );
	gdouble end, dur;
	gint    lane;
	guint   k;

	if( idx < 0 || idx >= (gint)tr->len )
	{
		img_music_tracks_free( tr );
		return;
	}
	end = g_array_index( tr, MusicTrack, idx ).start + g_array_index( tr, MusicTrack, idx ).dur;
	dur = g_array_index( tr, MusicTrack, idx ).dur;
	img_music_tracks_free( tr );
	if( track_locked( idx ) )
	{
		tl_message( _("This row is locked (padlock on the left).") );
		return;
	}
	lane = track_lane( idx );
	music_freeze();
	movers_collect( end, lane, idx );
	img_music_remove( G, idx );
	for( k = 0; k < mv_idx->len; k++ )
		if( g_array_index( mv_idx, gint, k ) > idx )
			g_array_index( mv_idx, gint, k )--;
	movers_apply( -MIN( dur, mv_min ) );
	sel_track = -1;
	tl_message( _("Music part removed and the gap closed.") );
	gtk_widget_queue_draw( tl_area );
}

/* previous/next edit point (@markers_only: previous/next marker) */
static void
jump( gint dir, gboolean markers_only )
{
	GArray *p;
	gdouble now = cursor_t >= 0 ? cursor_t : 0, best = -1;
	guint   i;

	if( markers_only )
	{
		p = g_array_new( FALSE, FALSE, sizeof( gdouble ) );
		for( i = 0; markers && i < markers->len; i++ )
			g_array_append_val( p, g_array_index( markers, Marker, i ).t );
	}
	else
		p = snap_points( -1, FALSE, TRUE );
	for( i = 0; i < p->len; i++ )
	{
		gdouble v = g_array_index( p, gdouble, i );
		if( dir > 0 && v > now + 0.005 && ( best < 0 || v < best ) )
			best = v;
		if( dir < 0 && v < now - 0.005 && ( best < 0 || v > best ) )
			best = v;
	}
	g_array_free( p, TRUE );
	if( best >= 0 )
	{
		seek_grid = 100;
		seek_to( best );
		seek_grid = 20;
	}
	else
		tl_message( markers_only ? _("No more markers that way.") : _("No more edit points that way.") );
}

static void
marker_toggle_at_cursor( void )
{
	gdouble t = cursor_t >= 0 ? cursor_t : 0;
	gint    m = marker_near( t, 3.0 / pps );

	if( m >= 0 )
	{
		marker_remove( m );
		tl_message( _("Marker removed.") );
	}
	else
	{
		marker_add( t, NULL );
		tl_message( _("Marker added. Right-click it on the ruler to rename or delete it; Ctrl+Left/Right jumps between markers.") );
	}
	img_taint_project( G );
	gtk_widget_queue_draw( tl_area );
}

static void
marker_clicked( GtkButton *b, gpointer d )
{
	(void)b; (void)d;
	marker_toggle_at_cursor();
	gtk_widget_grab_focus( tl_area );
}

static void
snap_toggled( GtkToggleButton *b, gpointer d )
{
	(void)d;
	snap_on = gtk_toggle_button_get_active( b );
	tl_message( snap_on ? _("Snap on: edges stick to slide edges, music, markers and the marked time.")
						: _("Snap off.") );
	gtk_widget_grab_focus( tl_area );
}

static void
split_clicked( GtkButton *b, gpointer d )
{
	(void)b; (void)d;
	split_now();
}

static void
delete_clicked( GtkButton *b, gpointer d )
{
	(void)b; (void)d;
	delete_now();
}

static void set_zoom( gdouble p );

static gboolean
key_cb( GtkEventControllerKey *c, guint keyval, guint code, GdkModifierType st, gpointer d )
{
	gboolean shift = ( st & GDK_SHIFT_MASK ) != 0, ctrl = ( st & GDK_CONTROL_MASK ) != 0, alt = ( st & GDK_ALT_MASK ) != 0;
	gdouble  total, fr;
	GArray  *bl;
	(void)c; (void)code; (void)d;

	switch( keyval )
	{
		case GDK_KEY_Escape:
			rng_a = rng_b = -1;
			set_tool( TOOL_SELECT );
			gtk_widget_queue_draw( tl_area );
			return( TRUE );
		case GDK_KEY_s: case GDK_KEY_S:
			if( ctrl )
				return( FALSE );
			split_now();
			return( TRUE );
		case GDK_KEY_r: case GDK_KEY_R:
			if( shift && ! ctrl )     /* Kdenlive: Shift+R cuts at the playhead */
			{
				split_now();
				return( TRUE );
			}
			return( FALSE );
		case GDK_KEY_x: case GDK_KEY_X:
			if( ctrl )
				return( FALSE );
			if( shift )
				extract_range( rng_a, rng_b );
			else
				set_tool( TOOL_RAZOR );
			return( TRUE );
		case GDK_KEY_m: case GDK_KEY_M:
			if( ctrl )
				return( FALSE );
			set_tool( TOOL_SPACER );
			return( TRUE );
		case GDK_KEY_z: case GDK_KEY_Z:
			if( ctrl )
				return( FALSE );     /* Ctrl+Z is undo */
			if( rng_a >= 0 && rng_b > rng_a )
				delete_now();        /* lift: remove the zone, leave the gap */
			else
				tl_message( _("Select a zone first: drag on the ruler, or press I and O.") );
			return( TRUE );
		case GDK_KEY_g: case GDK_KEY_G:
			if( ctrl )
				return( FALSE );
			marker_toggle_at_cursor();
			return( TRUE );
		case GDK_KEY_i: case GDK_KEY_I:
		case GDK_KEY_o: case GDK_KEY_O:
			if( ctrl )
				return( FALSE );
			{
				gdouble t = cursor_t >= 0 ? cursor_t : 0;
				gboolean in = ( keyval == GDK_KEY_i || keyval == GDK_KEY_I );

				zone_keys = TRUE;
				if( in )
				{
					rng_a = t;
					if( rng_b < rng_a )
						rng_b = -1;
				}
				else
				{
					rng_b = t;
					if( rng_a < 0 || rng_a > rng_b )
						rng_a = MIN( 0, rng_b );
				}
				if( rng_a >= 0 && rng_b > rng_a )
				{
					gchar *m = g_strdup_printf( _("Zone %.2f s to %.2f s. Z lifts it (leaves a gap), Shift+X extracts it (closes the gap), S cuts at both ends."), rng_a, rng_b );
					tl_message( m );
					g_free( m );
					gtk_widget_set_sensitive( tl_del_btn, TRUE );
				}
				else
					tl_message( in ? _("Zone start set (I). Now mark the end and press O.") : _("Zone end set (O).") );
				gtk_widget_queue_draw( tl_area );
			}
			return( TRUE );
		case GDK_KEY_Delete: case GDK_KEY_BackSpace: case GDK_KEY_KP_Delete:
			if( shift && sel_track >= 0 )
				ripple_delete_track( sel_track );
			else
				delete_now();
			return( TRUE );
		case GDK_KEY_Home:
			seek_to( 0 );
			return( TRUE );
		case GDK_KEY_End:
			bl = blocks_build( &total );
			g_array_free( bl, TRUE );
			seek_to( total );
			return( TRUE );
		case GDK_KEY_Left: case GDK_KEY_Right:
		{
			gint dir = keyval == GDK_KEY_Left ? -1 : 1;

			if( alt )
				jump( dir, FALSE );
			else if( ctrl )
				jump( dir, TRUE );
			else
			{
				fr = G->preview_fps > 0 ? 1.0 / G->preview_fps : 0.04;
				if( shift )
					fr = 1;
				seek_grid = 100;
				seek_to( MAX( 0, ( cursor_t >= 0 ? cursor_t : 0 ) + dir * fr ) );
				seek_grid = 20;
			}
			return( TRUE );
		}
		case GDK_KEY_Up: case GDK_KEY_Down:
			jump( keyval == GDK_KEY_Up ? -1 : 1, FALSE );
			return( TRUE );
		case GDK_KEY_plus: case GDK_KEY_equal: case GDK_KEY_KP_Add:
			set_zoom( pps * 1.3 );
			return( TRUE );
		case GDK_KEY_minus: case GDK_KEY_KP_Subtract:
			set_zoom( pps / 1.3 );
			return( TRUE );
	}
	return( FALSE );
}

static gdouble
music_y( void )
{
	return( TOP_PAD + RULER_H + GAP + SLIDE_H + GAP + TITLES_H + GAP + CLIP_H + GAP );
}

/* returns the track index under (x,y) or -1; zone 1 fade-in, 2 fade-out, 3 body */
static gint
music_hit( gdouble x, gdouble y, gint *zone )
{
	GArray *tr;
	gdouble y0 = music_y();
	gint found = -1;
	guint i;

	*zone = 0;
	gint *lanes, yl;

	if( y < y0 - 2 || y > y0 + ( MUSIC_LANES - 1 ) * MUSIC_STEP + MUSIC_H + 2 )
		return( -1 );
	yl = (gint)floor( ( y - y0 + 2 ) / MUSIC_STEP );
	yl = CLAMP( yl, 0, MUSIC_LANES - 1 );
	tr = img_music_tracks( G );
	lanes = lanes_of( tr );
	for( i = 0; i < tr->len && found < 0; i++ )
	{
		MusicTrack *t = &g_array_index( tr, MusicTrack, i );
		gdouble y0s = y0 + lanes[i] * MUSIC_STEP;
		gdouble xa = PAD_L + t->start * pps, wd = t->dur * pps;
		gdouble hin = xa + t->fin * pps + 5, hout = xa + wd - t->fout * pps - 6;

		if( x < xa || x > xa + wd || lanes[i] != yl )
			continue;
		found = (gint)i;
		if( fabs( x - hout ) <= 8 && y < y0s + 14 && fabs( x - hout ) <= fabs( x - hin ) )
			*zone = 2;
		else if( fabs( x - hin ) <= 8 && y < y0s + 14 )
			*zone = 1;
		else if( x - xa < 6 && wd > 24 )
			*zone = 4;
		else if( xa + wd - x < 6 && wd > 24 )
			*zone = 5;
		else
			*zone = 3;
	}
	g_free( lanes );
	img_music_tracks_free( tr );
	return( found );
}

/* title layer under (x,y): its index, zone 1 left edge, 2 right edge, 3 body */
static gint
layer_hit( gdouble x, gdouble y, gint *zone )
{
	gint i, best = -1;

	*zone = 0;
	for( i = img_layers_count() - 1; i >= 0; i-- )
	{
		ImgLayer *l = img_layer_nth( i );
		gdouble   yl = y_of_lane( l->lane ), xa = PAD_L + l->start * pps, xb = PAD_L + ( l->start + l->dur ) * pps;

		if( y < yl - 1 || y > yl + TITLE_H + 1 || x < xa - 3 || x > xb + 3 )
			continue;
		*zone = ( x - xa < EDGE && xb - xa > 2 * EDGE ) ? 1 : ( xb - x < EDGE && xb - xa > 2 * EDGE ? 2 : 3 );
		if( xb - xa <= 2 * EDGE )
			*zone = fabs( x - xb ) < fabs( x - xa ) ? 2 : 1;
		best = i;
		break;
	}
	return( best );
}

static gdouble
snap_dur( gdouble d )
{
	return( MAX( MIN_STILL, floor( d * 10 + 0.5 ) / 10 ) );
}

static void
set_cursor( const gchar *name )
{
	gtk_widget_set_cursor_from_name( tl_area, name );
}

static void
motion_cb( GtkEventControllerMotion *c, gdouble x, gdouble y, gpointer d )
{
	GArray *blocks; gdouble total; gint zone; Block *b;
	GdkModifierType st = gtk_event_controller_get_current_event_state( GTK_EVENT_CONTROLLER( c ) );
	(void)d;

	hover_x = x;
	hover_y = y;
	hover_shift = ( st & GDK_SHIFT_MASK ) != 0;
	if( drag_kind != D_NONE )
		return;
	if( tool == TOOL_RAZOR )
	{
		set_cursor( "crosshair" );
		gtk_widget_queue_draw( tl_area );
		return;
	}
	if( tool == TOOL_SPACER )
	{
		set_cursor( y > TOP_PAD + RULER_H ? "col-resize" : "default" );
		return;
	}
	{
		gint mz, mi = music_hit( x, y, &mz );
		if( mi >= 0 )
		{
			if( tool == TOOL_SLIP )
				set_cursor( mz == 3 ? "ew-resize" : "default" );
			else if( tool == TOOL_RIPPLE || tool == TOOL_ROLL )
				set_cursor( mz == 4 || mz == 5 ? "col-resize" : "default" );
			else
				set_cursor( mz == 3 ? "grab" : "ew-resize" );
			return;
		}
		if( y >= TOP_PAD && y < TOP_PAD + RULER_H + 2 )
		{
			set_cursor( "col-resize" );
			return;
		}
	}
	blocks = blocks_build( &total );
	if( tool == TOOL_SELECT || tool == TOOL_RANGE )
	{
		gint tz;
		if( layer_hit( x, y, &tz ) >= 0 )
		{
			set_cursor( tz == 3 ? "grab" : "ew-resize" );
			g_array_free( blocks, TRUE );
			return;
		}
	}
	b = hit( blocks, x, y, &zone );
	if( tool == TOOL_SLIP )
		set_cursor( b && zone == 3 && b->s->video_path ? "ew-resize" : "default" );
	else if( tool == TOOL_RIPPLE || tool == TOOL_ROLL )
		set_cursor( zone == 1 || ( zone == 2 && tool == TOOL_RIPPLE ) ? "col-resize" : "default" );
	else
		set_cursor( ( zone == 1 || zone == 2 ) ? "ew-resize" : ( zone >= 3 ? "grab" : "default" ) );
	g_array_free( blocks, TRUE );
}

static void
leave_cb( GtkEventControllerMotion *c, gpointer d )
{
	(void)c; (void)d;
	hover_x = hover_y = -1;
	if( tool == TOOL_RAZOR )
		gtk_widget_queue_draw( tl_area );
}

static gint
index_for_drop( GArray *blocks, gdouble t, gdouble *line_t )
{
	guint i;
	gdouble pos = 0;

	for( i = 0; i < blocks->len; i++ )
	{
		Block *b = &g_array_index( blocks, Block, i );
		gdouble mid = b->t_still + b->d_still / 2;

		if( t < mid )
		{
			*line_t = b->t_trans;
			return( (gint)i );
		}
		pos = b->t_still + b->d_still;
	}
	*line_t = pos;
	return( (gint)blocks->len );
}

/* ---- Kdenlive tools: dragging ---------------------------------------------- */

static slide_struct *
slide_nth( gint i )
{
	GtkTreeIter   it;
	slide_struct *s = NULL;

	if( i >= 0 && gtk_tree_model_iter_nth_child( GTK_TREE_MODEL( G->thumbnail_model ), &it, NULL, i ) )
		gtk_tree_model_get( GTK_TREE_MODEL( G->thumbnail_model ), &it, 1, &s, -1 );
	return( s );
}

static gdouble
r100( gdouble v )
{
	return( floor( v * 100 + 0.5 ) / 100 );
}

/* Press with Razor, Spacer, Ripple, Roll or Slip. TRUE when handled. */
static gboolean
tool_drag_begin( GtkGesture *g, gdouble x, gdouble y )
{
	GdkModifierType st = gtk_event_controller_get_current_event_state( GTK_EVENT_CONTROLLER( g ) );
	gboolean shift = ( st & GDK_SHIFT_MASK ) != 0, ctrl = ( st & GDK_CONTROL_MASK ) != 0;
	gint     row = row_at( y ), mz, mi, zone;
	GArray  *bl;
	gdouble  total;
	Block   *b;

	if( tool == TOOL_SELECT || tool == TOOL_RANGE )
		return( FALSE );
	if( y < TOP_PAD + RULER_H + 2 )
		return( FALSE );      /* the ruler marks and selects with every tool */
	drag_start_x = x;
	hover_x = x;
	tool_shift = 0;
	snap_line = -1;
	roll_b = -1;
	gtk_widget_grab_focus( tl_area );

	if( tool == TOOL_RAZOR )
	{
		gdouble t = snap_time( x2t( x ), -1, TRUE );

		/* clips are cut on a 0.1 s grid: cut the music on the same one */
		if( snap_line < 0 )
			t = floor( t * 10 + 0.5 ) / 10;
		razor_cut( t, row, shift );
		snap_line = -1;
		drag_kind = D_RAZOR;
		drag_index = 0;
		return( TRUE );
	}
	if( tool == TOOL_SPACER )
	{
		gint lane = ( ctrl && IS_MUSIC_ROW( row ) ) ? row - ROW_MUSIC0 : -1;

		drag_start_val = x2t( x );
		music_freeze();
		movers_collect( drag_start_val, lane, -1 );
		if( lane < 0 )
			markers_follow_begin( drag_start_val );
		if( mv_idx->len == 0 )
		{
			tl_message( _("Spacer: there is no music after this point to move.") );
			return( TRUE );
		}
		drag_kind = D_SPACER;
		drag_index = 0;
		return( TRUE );
	}

	mi = music_hit( x, y, &mz );
	if( mi >= 0 )
	{
		GArray     *tr;
		MusicTrack *t;

		sel_track = mi;
		gtk_widget_set_sensitive( tl_del_btn, TRUE );
		if( track_locked( mi ) )
		{
			tl_message( _("This row is locked (padlock on the left).") );
			gtk_widget_queue_draw( tl_area );
			return( TRUE );
		}
		tr = img_music_tracks( G );
		t = &g_array_index( tr, MusicTrack, mi );
		drag_index = mi;
		drag_tstart = t->start; drag_tin = t->in; drag_tdur = t->dur;
		drag_tfin = t->fin; drag_tfout = t->fout;
		if( tool == TOOL_SLIP && mz == 3 )
		{
			drag_kind = D_SLIP_MUSIC;
			drag_start_val = t->in;
			if( t->secs - t->dur < 0.05 )
				tl_message( _("The whole file is used: shorten the music part first (drag its edge) to have something to slip.") );
		}
		else if( tool == TOOL_RIPPLE && ( mz == 4 || mz == 5 ) )
		{
			gint lane = track_lane( mi );

			music_freeze();
			movers_collect( t->start + t->dur, lane, mi );
			drag_kind = mz == 4 ? D_RIP_MSTART : D_RIP_MEND;
		}
		else if( tool == TOOL_ROLL && ( mz == 4 || mz == 5 ) )
		{
			gint *ln = lanes_of( tr ), j, other = -1;

			for( j = 0; j < (gint)tr->len; j++ )
			{
				MusicTrack *u = &g_array_index( tr, MusicTrack, j );
				if( j == mi || ln[j] != ln[mi] )
					continue;
				if( mz == 5 && fabs( u->start - ( t->start + t->dur ) ) < 0.06 )
					other = j;
				if( mz == 4 && fabs( u->start + u->dur - t->start ) < 0.06 )
					other = j;
			}
			g_free( ln );
			if( other < 0 )
				tl_message( _("Roll needs two music parts that touch on the same row (cut one with the Razor).") );
			else
			{
				gint a = mz == 5 ? mi : other, bb = mz == 5 ? other : mi;
				MusicTrack *ta = &g_array_index( tr, MusicTrack, a ), *tb = &g_array_index( tr, MusicTrack, bb );

				music_freeze();
				drag_index = a;
				roll_b = bb;
				drag_tstart = ta->start;
				drag_tin = ta->in;
				roll_d0 = ta->dur;
				roll_in1 = tb->in;
				roll_st1 = tb->start;
				roll_d1 = tb->dur;
				drag_kind = D_ROLL_MUSIC;
			}
		}
		else
			tl_message( tool_hint( tool ) );
		img_music_tracks_free( tr );
		gtk_widget_queue_draw( tl_area );
		return( TRUE );
	}

	bl = blocks_build( &total );
	b = hit( bl, x, y, &zone );
	if( ! b )
	{
		g_array_free( bl, TRUE );
		return( TRUE );
	}
	if( ! b->selected || G->current_slide != b->s )
		img_select_nth_slide( G, b->index );
	if( row_locked( ROW_SLIDES ) )
	{
		tl_message( _("This row is locked (padlock on the left).") );
		g_array_free( bl, TRUE );
		return( TRUE );
	}
	drag_index = b->index;
	if( tool == TOOL_SLIP )
	{
		if( zone == 3 && b->s->video_path )
		{
			drag_kind = D_SLIP_CLIP;
			drag_start_val = b->s->video_start;
			if( b->s->video_len - img_video_src_len( b->s ) < 0.05 )
				tl_message( _("The whole clip is used: trim it first (Start/End or drag its edge) to have something to slip.") );
		}
		else
			tl_message( _("Slip works on video clips and music parts.") );
	}
	else if( tool == TOOL_RIPPLE && ( zone == 1 || zone == 2 ) )
	{
		music_freeze();
		movers_collect( zone == 1 ? b->t_still + b->d_still : b->t_still, -1, -1 );
		markers_follow_begin( zone == 1 ? b->t_still + b->d_still : b->t_still );
		drag_kind = zone == 1 ? D_RIP_STILL : D_RIP_TRANS;
		drag_start_val = zone == 1 ? b->s->duration : b->s->speed;
		drag_w0 = b->t_still;
		roll_vs0 = b->s->video_start;
	}
	else if( tool == TOOL_ROLL && zone == 1 )
	{
		if( b->index + 1 >= (gint)bl->len )
			tl_message( _("The last slide has nothing after it to roll with: use Ripple or Select.") );
		else
		{
			Block *n = &g_array_index( bl, Block, b->index + 1 );

			drag_kind = D_ROLL_SLIDE;
			roll_b = n->index;
			roll_d0 = b->d_still;
			roll_d1 = n->d_still;
			roll_vs0 = b->s->video_start;
			roll_vs1 = n->s->video_start;
			drag_w0 = b->t_still;
		}
	}
	else
		tl_message( tool_hint( tool ) );
	g_array_free( bl, TRUE );
	return( TRUE );
}

static void
tool_drag_update( gdouble dx )
{
	gdouble dt = dx / pps;

	hover_x = drag_start_x + dx;
	switch( drag_kind )
	{
		case D_SPACER:
		{
			gdouble first = G_MAXDOUBLE, sh;
			guint   k;

			for( k = 0; k < mv_start->len; k++ )
				first = MIN( first, g_array_index( mv_start, gdouble, k ) );
			sh = snap_time( first + dt, -2, TRUE ) - first;
			if( snap_line < 0 )
				sh = dt;
			sh = r100( MAX( sh, -mv_min ) );
			movers_apply( sh );
			markers_follow( sh );
			tool_shift = sh;
			break;
		}
		case D_SLIP_MUSIC:
		{
			GArray *tr = img_music_tracks( G );

			if( drag_index < (gint)tr->len )
			{
				MusicTrack *t = &g_array_index( tr, MusicTrack, drag_index );
				gdouble nin = r100( CLAMP( drag_start_val - dt, 0, MAX( 0, t->secs - drag_tdur ) ) );

				img_music_set_cut( G, drag_index, nin, drag_tdur );
				tool_shift = nin - drag_start_val;
			}
			img_music_tracks_free( tr );
			break;
		}
		case D_SLIP_CLIP:
		{
			slide_struct *s = slide_nth( drag_index );

			if( s && s->video_path )
			{
				/* dragging moves the picture: seconds of the file at the clip's speed */
				gdouble ns = r100( CLAMP( drag_start_val - dt * img_video_speed( s ), 0, MAX( 0, s->video_len - img_video_src_len( s ) ) ) );

				img_video_set_trim( G, s, ns, s->duration, FALSE );
				tool_shift = ns - drag_start_val;
			}
			break;
		}
		case D_RIP_MEND:
		{
			GArray *tr = img_music_tracks( G );

			if( drag_index < (gint)tr->len )
			{
				MusicTrack *t = &g_array_index( tr, MusicTrack, drag_index );
				gdouble nl = drag_tdur + dt, e = snap_time( drag_tstart + nl, -2, TRUE );

				if( snap_line >= 0 )
					nl = e - drag_tstart;
				nl = r100( CLAMP( nl, 0.5, MAX( 0.5, t->secs - drag_tin ) ) );
				img_music_set_cut( G, drag_index, drag_tin, nl );
				tool_shift = nl - drag_tdur;
				movers_apply( tool_shift );
			}
			img_music_tracks_free( tr );
			break;
		}
		case D_RIP_MSTART:
		{
			gdouble nin = r100( CLAMP( drag_tin + dt, 0, drag_tin + drag_tdur - 0.5 ) ), sh = nin - drag_tin;

			img_music_set_cut( G, drag_index, nin, drag_tdur - sh );
			tool_shift = -sh;
			movers_apply( tool_shift );
			break;
		}
		case D_RIP_STILL:
		{
			slide_struct *s = slide_nth( drag_index );
			gdouble nd, e;

			if( ! s )
				break;
			nd = snap_dur( drag_start_val + dt );
			e = snap_time( drag_w0 + nd, -2, TRUE );
			if( snap_line >= 0 && s->no_points == 0 && fabs( e - drag_w0 - s->duration ) > 0.001 )
				nd = MAX( MIN_STILL, r100( e - drag_w0 ) );
			if( s->video_path )
				img_video_set_trim( G, s, roll_vs0, MIN( nd, MAX( MIN_STILL, img_video_max_out( s, roll_vs0 ) ) ), FALSE );
			else
				img_slide_apply_duration( G, s, nd );
			sync_duration_spin();
			tool_shift = s->duration - drag_start_val;
			movers_apply( tool_shift );
			markers_follow( tool_shift );
			break;
		}
		case D_RIP_TRANS:
		{
			gdouble want = drag_start_val + dt;
			slide_struct *s = slide_nth( drag_index );

			if( ! s )
				break;
			img_set_trans_seconds( G, want );
			tool_shift = (gdouble)s->speed - drag_start_val;
			movers_apply( tool_shift );
			markers_follow( tool_shift );
			break;
		}
		case D_ROLL_SLIDE:
		{
			slide_struct *a = slide_nth( drag_index ), *b = slide_nth( roll_b );
			gboolean whole;
			gdouble lo, hi, e;

			if( ! a || ! b )
				break;
			whole = ( a->no_points > 0 || b->no_points > 0 );
			dt = whole ? floor( dt + 0.5 ) : floor( dt * 10 + 0.5 ) / 10;
			e = snap_time( drag_w0 + roll_d0 + dt, -1, TRUE );
			if( snap_line >= 0 && ! whole && fabs( e - drag_w0 - a->duration ) > 0.001 )
				dt = r100( e - drag_w0 - roll_d0 );
			lo = MIN_STILL - roll_d0;
			hi = roll_d1 - MIN_STILL;
			if( a->video_path )
				hi = MIN( hi, img_video_max_out( a, roll_vs0 ) - roll_d0 );
			if( b->video_path && ! b->video_reverse && img_video_passes( b ) == 1 )
				lo = MAX( lo, -roll_vs1 / img_video_speed( b ) );
			if( hi < lo )
				break;
			dt = CLAMP( dt, lo, hi );
			if( a->video_path )
				img_video_set_trim( G, a, roll_vs0, roll_d0 + dt, FALSE );
			else
				img_slide_apply_duration( G, a, roll_d0 + dt );
			if( b->video_path )
				img_video_set_trim( G, b, img_video_front_start( b, roll_vs1, dt ), roll_d1 - dt, FALSE );
			else
				img_slide_apply_duration( G, b, roll_d1 - dt );
			sync_duration_spin();
			tool_shift = dt;
			break;
		}
		case D_ROLL_MUSIC:
		{
			GArray *tr = img_music_tracks( G );

			if( drag_index < (gint)tr->len && roll_b < (gint)tr->len )
			{
				MusicTrack *ta = &g_array_index( tr, MusicTrack, drag_index ), *tb = &g_array_index( tr, MusicTrack, roll_b );
				gdouble lo = MAX( 0.5 - roll_d0, -roll_in1 ), hi = MIN( ta->secs - drag_tin - roll_d0, roll_d1 - 0.5 );
				gdouble e = snap_time( drag_tstart + roll_d0 + dt, -2, TRUE ), bfin = tb->fin, bfout = tb->fout;

				if( snap_line >= 0 )
					dt = e - drag_tstart - roll_d0;
				dt = r100( CLAMP( dt, lo, MAX( lo, hi ) ) );
				img_music_set_cut( G, drag_index, drag_tin, roll_d0 + dt );
				img_music_set_track( G, roll_b, TRUE, roll_st1 + dt, bfin, bfout );
				img_music_set_cut( G, roll_b, roll_in1 + dt, roll_d1 - dt );
				tool_shift = dt;
			}
			img_music_tracks_free( tr );
			break;
		}
	}
	gtk_widget_queue_draw( tl_area );
}

static void
tool_drag_end( void )
{
	gchar *m = NULL;

	switch( drag_kind )
	{
		case D_SLIP_CLIP:
		{
			slide_struct *s = slide_nth( drag_index );
			if( s )
				img_video_set_trim( G, s, s->video_start, s->duration, TRUE );   /* new thumbnail */
			m = g_strdup_printf( _("Clip now starts %.2f s into the file."), s ? s->video_start : 0 );
			break;
		}
		case D_ROLL_SLIDE:
		{
			slide_struct *b = slide_nth( roll_b );
			if( b && b->video_path )
				img_video_set_trim( G, b, b->video_start, b->duration, TRUE );
			m = g_strdup_printf( _("Cut moved by %+.2f s; total length unchanged."), tool_shift );
			break;
		}
		case D_ROLL_MUSIC:
			m = g_strdup_printf( _("Cut moved by %+.2f s; total length unchanged."), tool_shift );
			break;
		case D_SPACER:
		case D_RIP_STILL: case D_RIP_TRANS: case D_RIP_MEND: case D_RIP_MSTART:
			if( mv_idx && mv_idx->len && fabs( tool_shift ) > 0.004 )
				m = g_strdup_printf( ngettext( "%d music part moved by %+.2f s.", "%d music parts moved by %+.2f s.", mv_idx->len ),
									 (gint)mv_idx->len, tool_shift );
			break;
		case D_SLIP_MUSIC:
			m = g_strdup_printf( _("Music part now starts %.2f s into the file."), drag_start_val + tool_shift );
			break;
	}
	if( m )
	{
		tl_message( m );
		g_free( m );
	}
	if( mv_idx )
		g_array_set_size( mv_idx, 0 );
	if( mk_from >= 0 )
		img_taint_project( G );
	mk_from = -1;
	roll_b = -1;
	snap_line = -1;
}

/* A title layer was clicked: the side panel shows it, and the slide under it
 * becomes the current one, so the editing view shows the title over it. */
static void
title_pick( gint li )
{
	ImgLayer *l = img_layer_nth( li );
	gdouble   total;
	GArray   *bl;
	guint     k;

	if( ! l )
		return;
	sel_track = -1;
	last_pick = 2;
	img_layer_select( G, li );
	bl = blocks_build( &total );
	for( k = 0; k < bl->len; k++ )
	{
		Block *b = &g_array_index( bl, Block, k );
		gdouble end = b->t_still + b->d_still;

		if( l->start < end - 0.001 && l->start + l->dur > b->t_trans )
		{
			if( G->current_slide != b->s && ! ( G->current_slide &&
				l->start < img_slide_start_time( G, G->current_slide ) + ( G->current_slide->render ? G->current_slide->speed : 0 ) + G->current_slide->duration &&
				l->start + l->dur > img_slide_start_time( G, G->current_slide ) ) )
				img_select_nth_slide( G, b->index );
			break;
		}
	}
	g_array_free( bl, TRUE );
	img_layer_select( G, li );
	gtk_widget_set_sensitive( tl_del_btn, TRUE );
	tl_message( _("Title selected: edit it in the side panel; drag it, its edges or to the other track (T1/T2). Delete removes it.") );
}

/* New title of template @tpl at @t on track @lane (4 s, or up to the next title) */
static void
title_add_at( gdouble t, gint lane, gint tpl )
{
	gint li = img_layer_add( G, tpl, MAX( 0, r100( t ) ), 4.0, lane );

	title_pick( li );
	img_timeline_refresh();
}

static void
drag_begin_cb( GtkGestureDrag *g, gdouble x, gdouble y, gpointer d )
{
	GArray *blocks; gdouble total; gint zone; Block *b;
	(void)d;

	drag_kind = D_NONE; drag_index = -1; drag_moved = FALSE; drop_t = -1;
	snap_line = -1;
	if( tool_drag_begin( GTK_GESTURE( g ), x, y ) )
		return;
	if( y > TOP_PAD + RULER_H + 2 )
		last_pick = 0;
	{
		gint mz, mi = music_hit( x, y, &mz );
		if( ( y >= TOP_PAD && y < TOP_PAD + RULER_H + 2 ) || ( sel_tool && y >= TOP_PAD ) )
		{
			if( sel_tool && mi >= 0 )
				sel_track = mi;
			drag_kind = D_SEEK;
			drag_index = 0;
			drag_start_x = x;
			if( ! zone_keys )
				rng_a = rng_b = -1;   /* a zone set with I/O stays until Esc */
			gtk_widget_set_sensitive( tl_del_btn, sel_track >= 0 || ( rng_a >= 0 && rng_b > rng_a ) );
			if( sel_tool && mi >= 0 )
				gtk_widget_queue_draw( tl_area );
			{
				gdouble t = snap_time( x2t( x ), -1, FALSE );
				if( snap_line >= 0 )
					seek_grid = 100;
				seek_to( t );
				seek_grid = 20;
			}
			drag_start_val = cursor_t;
			gtk_widget_grab_focus( tl_area );
			return;
		}
		if( mi < 0 && sel_track >= 0 )
			sel_track = -1;
		if( mi >= 0 && track_locked( mi ) )
		{
			sel_track = mi;
			gtk_widget_set_sensitive( tl_del_btn, TRUE );
			tl_message( _("This row is locked (padlock on the left).") );
			gtk_widget_queue_draw( tl_area );
			return;
		}
		if( mi >= 0 )
		{
			GArray *tr;
			MusicTrack *t;

			music_pin_lanes();
			tr = img_music_tracks( G );
			t = &g_array_index( tr, MusicTrack, mi );
			drag_y0 = y;
			drag_index = mi;
			drag_start_x = x;
			drag_tstart = t->start; drag_tfin = t->fin; drag_tfout = t->fout;
			drag_tmanual = t->manual;
			drag_tin = t->in; drag_tdur = t->dur;
			sel_track = mi;
			drag_kind = mz == 1 ? D_MFIN : ( mz == 2 ? D_MFOUT : ( mz == 4 ? D_MCUTL : ( mz == 5 ? D_MCUTR : D_MSTART ) ) );
			gtk_widget_set_sensitive( tl_del_btn, TRUE );
			img_music_tracks_free( tr );
			gtk_widget_grab_focus( tl_area );
			return;
		}
	}
	{
		gint tz, li = layer_hit( x, y, &tz );
		if( li >= 0 )
		{
			ImgLayer *l = img_layer_nth( li );

			title_pick( li );
			drag_index = li;
			drag_layer = li;
			drag_start_x = x;
			drag_y0 = y;
			drag_w0 = l->start;
			drag_w1 = l->start + l->dur;
			drag_kind = tz == 1 ? D_TLEFT : ( tz == 2 ? D_TRIGHT : D_TBODY );
			if( row_locked( l->lane ? ROW_TITLE2 : ROW_TITLE ) )
			{
				drag_kind = D_NONE;
				drag_layer = -1;
				tl_message( _("This row is locked (padlock on the left).") );
			}
			gtk_widget_grab_focus( tl_area );
			return;
		}
	}
	blocks = blocks_build( &total );
	b = hit( blocks, x, y, &zone );
	if( b )
	{
		drag_index = b->index;
		drag_start_x = x;
		/* select the slide first: the side panel follows */
		if( ! b->selected || G->current_slide != b->s )
			img_select_nth_slide( G, b->index );
		if( zone == 1 )      { drag_kind = D_STILL; drag_start_val = b->s->duration; }
		else if( zone == 2 ) { drag_kind = D_TRANS; drag_start_val = b->s->speed; }
		else                 { drag_kind = D_MOVE;  drag_start_val = b->t_trans; }
		if( zone >= 3 )
			cursor_t = MAX( 0, floor( ( x - PAD_L ) / pps * 20 + 0.5 ) / 20 );   /* mark where you clicked */
		if( row_locked( ROW_SLIDES ) )
		{
			drag_kind = D_NONE;
			tl_message( _("This row is locked (padlock on the left).") );
		}
	}
	g_array_free( blocks, TRUE );
	gtk_widget_grab_focus( tl_area );
}

static void
drag_update_cb( GtkGestureDrag *g, gdouble dx, gdouble dy, gpointer d )
{
	GArray *blocks; gdouble total;
	(void)g; (void)d;

	if( drag_kind == D_NONE || drag_index < 0 )
		return;
	hover_x = drag_start_x + dx;
	if( drag_kind >= D_RAZOR )
	{
		tool_drag_update( dx );
		return;
	}
	if( drag_kind == D_SEEK )
	{
		if( fabs( dx ) > 6 )
		{
			/* dragging along the ruler selects a range */
			gdouble t1 = MAX( 0, floor( ( drag_start_x + dx - PAD_L ) / pps * 20 + 0.5 ) / 20 );
			gdouble ts = snap_time( x2t( drag_start_x + dx ), -1, FALSE );

			if( snap_line >= 0 )
				t1 = ts;

			rng_a = MIN( drag_start_val, t1 );
			rng_b = MAX( drag_start_val, t1 );
			zone_keys = FALSE;
			cursor_t = rng_a;
			gtk_widget_set_sensitive( tl_del_btn, TRUE );
			gtk_widget_queue_draw( tl_area );
		}
		else
		{
			if( ! zone_keys )
				rng_a = rng_b = -1;
			seek_to( ( drag_start_x + dx - PAD_L ) / pps );
		}
		return;
	}
	if( drag_kind == D_MCUTL || drag_kind == D_MCUTR )
	{
		GArray *tr = img_music_tracks( G );
		MusicTrack *t;
		gdouble dt = floor( dx / pps * 10 + 0.5 ) / 10;

		if( drag_index >= (gint)tr->len )
		{
			img_music_tracks_free( tr );
			return;
		}
		t = &g_array_index( tr, MusicTrack, drag_index );
		{
			/* magnet: the moving edge sticks to edit points */
			gdouble edge = drag_kind == D_MCUTL ? drag_tstart + dt : drag_tstart + drag_tdur + dt;
			gdouble se = snap_time( edge, drag_index, TRUE );
			if( snap_line >= 0 )
				dt = r100( dt + se - edge );
		}
		if( drag_kind == D_MCUTL )
		{
			gdouble nin = CLAMP( drag_tin + dt, 0, drag_tin + drag_tdur - 0.5 );
			gdouble sh = nin - drag_tin;
			img_music_set_track( G, drag_index, TRUE, MAX( 0, drag_tstart + sh ), MAX( 0, t->fin ), t->fout );
			img_music_set_cut( G, drag_index, nin, drag_tdur - sh );
		}
		else
		{
			gdouble nl = CLAMP( drag_tdur + dt, 0.5, MAX( 0.5, t->secs - drag_tin ) );
			img_music_set_cut( G, drag_index, drag_tin, nl );
		}
		set_cursor( "ew-resize" );
		img_music_tracks_free( tr );
		gtk_widget_queue_draw( tl_area );
		return;
	}
	if( drag_kind >= D_TBODY && drag_kind <= D_TRIGHT )
	{
		ImgLayer *l = img_layer_nth( drag_index );
		gdouble   dt = dx / pps, len = drag_w1 - drag_w0, sh;

		if( ! l )
			return;
		/* a click to select the title must not move it: the drag starts
		 * only after the pointer has really moved */
		if( ! drag_moved )
		{
			if( fabs( dx ) < 5 && fabs( dy ) < 8 )
				return;
			drag_moved = TRUE;
		}
		if( drag_kind == D_TBODY )
			sh = snap_pair( drag_w0 + dt, drag_w1 + dt, -1 );
		else
		{
			gdouble edge = ( drag_kind == D_TLEFT ? drag_w0 : drag_w1 ) + dt;
			sh = snap_time( edge, -1, TRUE ) - edge;
		}
		if( snap_line >= 0 )
			dt += sh;
		if( drag_kind == D_TBODY )
		{
			gint row = row_at( drag_y0 + dy );

			l->start = MAX( 0, r100( drag_w0 + dt ) );
			l->dur = len;
			/* up or down: to the other title track */
			if( ( row == ROW_TITLE || row == ROW_TITLE2 ) && ! row_locked( row ) )
				l->lane = row == ROW_TITLE2 ? 1 : 0;
		}
		else if( drag_kind == D_TLEFT )
		{
			l->start = CLAMP( r100( drag_w0 + dt ), 0, drag_w1 - 0.2 );
			l->dur = drag_w1 - l->start;
		}
		else
			l->dur = MAX( 0.2, r100( drag_w1 + dt ) - drag_w0 );
		img_taint_project( G );
		img_template_timing_refresh( G );
		gtk_widget_queue_draw( G->image_area );
		set_cursor( drag_kind == D_TBODY ? "grabbing" : "ew-resize" );
		gtk_widget_queue_draw( tl_area );
		return;
	}
	if( drag_kind >= D_MSTART )
	{
		GArray *tr = img_music_tracks( G );
		MusicTrack *t;
		gdouble dt = dx / pps;

		if( drag_index >= (gint)tr->len )
		{
			img_music_tracks_free( tr );
			return;
		}
		t = &g_array_index( tr, MusicTrack, drag_index );
		if( drag_kind == D_MSTART )
		{
			/* up or down: to another music row, as in Kdenlive */
			gint row = row_at( drag_y0 + dy );
			if( IS_MUSIC_ROW( row ) && row - ROW_MUSIC0 != t->lane_pin - 1 && ! row_locked( row ) )
			{
				img_music_set_lane( G, drag_index, row - ROW_MUSIC0 );
				drag_moved = TRUE;
			}
			gdouble ns = MAX( 0, floor( ( drag_tstart + dt ) * 10 + 0.5 ) / 10 );
			gdouble sh = snap_pair( drag_tstart + dt, drag_tstart + t->dur + dt, drag_index );
			if( snap_line >= 0 )
				ns = MAX( 0, r100( drag_tstart + dt + sh ) );
			if( fabs( dx ) > 3 || drag_moved )
			{
				drag_moved = TRUE;
				img_music_set_track( G, drag_index, TRUE, ns, t->fin, t->fout );
			}
			set_cursor( "grabbing" );
		}
		else if( drag_kind == D_MFIN )
		{
			gdouble nf = CLAMP( floor( ( drag_tfin + dt ) * 10 + 0.5 ) / 10, 0, MAX( 0, t->dur - t->fout ) );
			img_music_set_track( G, drag_index, t->manual, t->start, nf, t->fout );
			set_cursor( "ew-resize" );
		}
		else
		{
			gdouble nf = CLAMP( floor( ( drag_tfout - dt ) * 10 + 0.5 ) / 10, 0, MAX( 0, t->dur - t->fin ) );
			img_music_set_track( G, drag_index, t->manual, t->start, t->fin, nf );
			set_cursor( "ew-resize" );
		}
		img_music_tracks_free( tr );
		{
			GArray *b2; gdouble tot;
			b2 = blocks_build( &tot );
			update_size( tot );
			g_array_free( b2, TRUE );
		}
		gtk_widget_queue_draw( tl_area );
		return;
	}
	blocks = blocks_build( &total );
	if( drag_index >= (gint)blocks->len )
	{
		g_array_free( blocks, TRUE );
		return;
	}
	if( drag_kind == D_STILL )
	{
		gdouble nd = snap_dur( drag_start_val + dx / pps );
		Block  *bk = &g_array_index( blocks, Block, drag_index );
		slide_struct *s = bk->s;
		gdouble e = snap_time( bk->t_still + drag_start_val + dx / pps, -1, TRUE );

		if( snap_line >= 0 && s->no_points == 0 && fabs( e - bk->t_still - bk->d_still ) > 0.001 )
			nd = MAX( MIN_STILL, r100( e - bk->t_still ) );

		if( s->video_path )
			nd = MIN( nd, MAX( MIN_STILL, img_video_max_out( s, s->video_start ) ) );
		if( fabs( nd - s->duration ) > 0.001 )
			gtk_spin_button_set_value( GTK_SPIN_BUTTON( G->duration ), nd );
		set_cursor( "ew-resize" );
	}
	else if( drag_kind == D_TRANS )
	{
		/* any length from 0.5 to 10 s, in steps of 0.1 s */
		img_set_trans_seconds( G, drag_start_val + dx / pps );
		set_cursor( "ew-resize" );
	}
	else if( drag_kind == D_MOVE )
	{
		gdouble t = ( drag_start_x + dx - PAD_L ) / pps, line;

		if( fabs( dx ) > 6 || drag_moved )
		{
			drag_moved = TRUE;
			drop_index = index_for_drop( blocks, t, &line );
			drop_t = line;
			set_cursor( "grabbing" );
		}
	}
	g_array_free( blocks, TRUE );
	gtk_widget_queue_draw( tl_area );
}

static void
drag_end_cb( GtkGestureDrag *g, gdouble dx, gdouble dy, gpointer d )
{
	(void)g; (void)d; (void)dx; (void)dy;

	if( drag_kind >= D_RAZOR )
		tool_drag_end();
	if( drag_kind == D_MOVE && drag_moved && drag_index >= 0 && drop_index >= 0 )
	{
		GtkTreeModel *m = GTK_TREE_MODEL( G->thumbnail_model );
		GtkTreeIter   a, b;
		gint          n = gtk_tree_model_iter_n_children( m, NULL );

		if( gtk_tree_model_iter_nth_child( m, &a, NULL, drag_index ) &&
			drop_index != drag_index && drop_index != drag_index + 1 )
		{
			if( drop_index >= n )
				gtk_list_store_move_before( G->thumbnail_model, &a, NULL );
			else if( gtk_tree_model_iter_nth_child( m, &b, NULL, drop_index ) )
				gtk_list_store_move_before( G->thumbnail_model, &a, &b );
			img_taint_project( G );
			img_select_nth_slide( G, drop_index > drag_index ? drop_index - 1 : drop_index );
			img_set_total_slideshow_duration( G );
			img_set_statusbar_message( G, 0 );
		}
	}
	drag_kind = D_NONE; drag_index = -1; drag_moved = FALSE; drop_t = -1;
	snap_line = -1;
	if( drag_layer >= 0 )
		img_layer_fit_lane( drag_layer );   /* never on top of another title of the same track */
	drag_layer = -1;
	set_cursor( tool == TOOL_RAZOR ? "crosshair" : "default" );
	dirty = TRUE;
	gtk_widget_queue_draw( tl_area );
}


/* ---- right click on a music track: fades and audio effects ---------------- */

static GtkWidget *fx_pop = NULL, *fx_fin, *fx_fout, *fx_vol, *fx_norm, *fx_chk[6];
static gint       fx_idx = -1;
static slide_struct *fx_clip = NULL;   /* set when the popover is for a clip's own sound */
static gboolean   fx_busy = FALSE;
static const gint fx_bits[6] = { FX_BASS, FX_TREBLE, FX_VOICE, FX_COMP, FX_ECHO, FX_MUTE };

static void
fx_apply( void )
{
	GArray *tr;
	gint    fx = 0, i;

	if( fx_busy )
		return;
	if( fx_clip )
	{
		for( i = 0; i < 6; i++ )
			if( gtk_check_button_get_active( GTK_CHECK_BUTTON( fx_chk[i] ) ) )
				fx |= fx_bits[i];
		fx_clip->video_fin = gtk_spin_button_get_value( GTK_SPIN_BUTTON( fx_fin ) );
		fx_clip->video_fout = gtk_spin_button_get_value( GTK_SPIN_BUTTON( fx_fout ) );
		fx_clip->video_db = gtk_range_get_value( GTK_RANGE( fx_vol ) );
		fx_clip->video_norm = gtk_check_button_get_active( GTK_CHECK_BUTTON( fx_norm ) );
		fx_clip->video_fx = fx;
		img_taint_project( G );
		gtk_widget_queue_draw( tl_area );
		return;
	}
	if( fx_idx < 0 )
		return;
	tr = img_music_tracks( G );
	if( fx_idx < (gint)tr->len )
	{
		MusicTrack *t = &g_array_index( tr, MusicTrack, fx_idx );

		for( i = 0; i < 6; i++ )
			if( gtk_check_button_get_active( GTK_CHECK_BUTTON( fx_chk[i] ) ) )
				fx |= fx_bits[i];
		img_music_set_track( G, fx_idx, t->manual,
							 t->start,
							 gtk_spin_button_get_value( GTK_SPIN_BUTTON( fx_fin ) ),
							 gtk_spin_button_get_value( GTK_SPIN_BUTTON( fx_fout ) ) );
		img_music_set_fx( G, fx_idx, gtk_range_get_value( GTK_RANGE( fx_vol ) ),
						  gtk_check_button_get_active( GTK_CHECK_BUTTON( fx_norm ) ), fx );
	}
	img_music_tracks_free( tr );
	gtk_widget_queue_draw( tl_area );
}

static void fx_changed( GtkWidget *w, gpointer d ) { (void)w; (void)d; fx_apply(); }

static void
fx_reset( GtkButton *b, gpointer d )
{
	gint i;
	(void)b; (void)d;
	fx_busy = TRUE;
	gtk_spin_button_set_value( GTK_SPIN_BUTTON( fx_fin ), 0 );
	gtk_spin_button_set_value( GTK_SPIN_BUTTON( fx_fout ), 0 );
	gtk_range_set_value( GTK_RANGE( fx_vol ), 0 );
	gtk_check_button_set_active( GTK_CHECK_BUTTON( fx_norm ), FALSE );
	for( i = 0; i < 6; i++ )
		gtk_check_button_set_active( GTK_CHECK_BUTTON( fx_chk[i] ), FALSE );
	fx_busy = FALSE;
	fx_apply();
}

static void
fx_closed( GtkPopover *p, gpointer d )
{
	(void)d;
	gtk_widget_unparent( GTK_WIDGET( p ) );
	if( GTK_WIDGET( p ) == fx_pop )
	{
		fx_pop = NULL;
		fx_clip = NULL;
	}
}

static GtkWidget *
fx_row( GtkWidget *box, const gchar *label, GtkWidget *w )
{
	GtkWidget *r = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 8 ), *l = gtk_label_new( label );

	gtk_label_set_xalign( GTK_LABEL( l ), 0 );
	gtk_widget_set_hexpand( l, TRUE );
	gtk_box_append( GTK_BOX( r ), l );
	gtk_box_append( GTK_BOX( r ), w );
	gtk_box_append( GTK_BOX( box ), r );
	return( w );
}

static void
fx_popup_full( gint idx, slide_struct *clip, gdouble x, gdouble y )
{
	GArray    *tr = NULL;
	MusicTrack *t = NULL;
	GtkWidget *box, *title, *b;
	GdkRectangle rc = { (gint)x, (gint)y, 1, 1 };
	const gchar *names[6];
	gint i, fx;
	gdouble fin, fout, vol;
	gboolean norm;
	const gchar *name;

	names[0] = _("Bass boost");
	names[1] = _("Treble boost");
	names[2] = _("Clean voice (rumble and hiss)");
	names[3] = _("Even out loud and soft parts");
	names[4] = _("Echo");
	names[5] = _("Mute");
	if( clip )
	{
		name = clip->video_lower1 && *clip->video_lower1 ? clip->video_lower1 : _("Clip sound");
		fin = clip->video_fin; fout = clip->video_fout; vol = clip->video_db;
		norm = clip->video_norm; fx = clip->video_fx;
	}
	else
	{
		tr = img_music_tracks( G );
		if( idx < 0 || idx >= (gint)tr->len )
		{
			img_music_tracks_free( tr );
			return;
		}
		t = &g_array_index( tr, MusicTrack, idx );
		name = t->name; fin = t->fin; fout = t->fout; vol = t->vol; norm = t->norm; fx = t->fx;
	}
	if( fx_pop )
		gtk_popover_popdown( GTK_POPOVER( fx_pop ) );
	fx_idx = clip ? -1 : idx;
	fx_clip = clip;
	fx_busy = TRUE;

	box = gtk_box_new( GTK_ORIENTATION_VERTICAL, 6 );
	gtk_widget_set_margin_top( box, 8 ); gtk_widget_set_margin_bottom( box, 8 );
	gtk_widget_set_margin_start( box, 10 ); gtk_widget_set_margin_end( box, 10 );
	title = gtk_label_new( name );
	gtk_widget_add_css_class( title, "heading" );
	gtk_label_set_ellipsize( GTK_LABEL( title ), PANGO_ELLIPSIZE_MIDDLE );
	gtk_label_set_max_width_chars( GTK_LABEL( title ), 32 );
	gtk_box_append( GTK_BOX( box ), title );

	fx_fin = fx_row( box, _("Fade in (s)"), gtk_spin_button_new_with_range( 0, 30, 0.5 ) );
	gtk_spin_button_set_value( GTK_SPIN_BUTTON( fx_fin ), fin );
	fx_fout = fx_row( box, _("Fade out (s)"), gtk_spin_button_new_with_range( 0, 30, 0.5 ) );
	gtk_spin_button_set_value( GTK_SPIN_BUTTON( fx_fout ), fout );
	fx_vol = gtk_scale_new_with_range( GTK_ORIENTATION_HORIZONTAL, -30, 12, 1 );
	gtk_widget_set_size_request( fx_vol, 150, -1 );
	gtk_scale_set_draw_value( GTK_SCALE( fx_vol ), TRUE );
	gtk_scale_add_mark( GTK_SCALE( fx_vol ), 0, GTK_POS_BOTTOM, NULL );
	fx_row( box, _("Volume (dB)"), fx_vol );
	gtk_range_set_value( GTK_RANGE( fx_vol ), vol );
	fx_norm = gtk_check_button_new_with_label( _("Normalize loudness") );
	gtk_widget_set_tooltip_text( fx_norm, _("Brings this track to a standard loudness (-16 LUFS), so tracks from different sources sound alike") );
	gtk_check_button_set_active( GTK_CHECK_BUTTON( fx_norm ), norm );
	gtk_box_append( GTK_BOX( box ), fx_norm );
	for( i = 0; i < 6; i++ )
	{
		fx_chk[i] = gtk_check_button_new_with_label( names[i] );
		gtk_check_button_set_active( GTK_CHECK_BUTTON( fx_chk[i] ), ( fx & fx_bits[i] ) != 0 );
		gtk_box_append( GTK_BOX( box ), fx_chk[i] );
		g_signal_connect( fx_chk[i], "toggled", G_CALLBACK( fx_changed ), NULL );
	}
	b = gtk_button_new_with_label( _("Reset audio effects") );
	g_signal_connect( b, "clicked", G_CALLBACK( fx_reset ), NULL );
	gtk_box_append( GTK_BOX( box ), b );

	g_signal_connect( fx_fin, "value-changed", G_CALLBACK( fx_changed ), NULL );
	g_signal_connect( fx_fout, "value-changed", G_CALLBACK( fx_changed ), NULL );
	g_signal_connect( fx_vol, "value-changed", G_CALLBACK( fx_changed ), NULL );
	g_signal_connect( fx_norm, "toggled", G_CALLBACK( fx_changed ), NULL );

	fx_pop = gtk_popover_new();
	gtk_popover_set_child( GTK_POPOVER( fx_pop ), box );
	gtk_widget_set_parent( fx_pop, tl_area );
	gtk_popover_set_pointing_to( GTK_POPOVER( fx_pop ), &rc );
	g_signal_connect( fx_pop, "closed", G_CALLBACK( fx_closed ), NULL );
	if( tr )
		img_music_tracks_free( tr );
	fx_busy = FALSE;
	if( ! clip )
	{
		sel_track = idx;
		gtk_widget_set_sensitive( tl_del_btn, TRUE );
	}
	gtk_popover_popup( GTK_POPOVER( fx_pop ) );
}

static void
fx_popup( gint idx, gdouble x, gdouble y )
{
	fx_popup_full( idx, NULL, x, y );
}

/* The clip (slide with sound) whose picture or sound bar is under x,y */
static slide_struct *
clip_hit( gdouble x, gdouble y )
{
	GArray       *bl;
	gdouble       total, y0 = TOP_PAD + RULER_H + GAP;
	slide_struct *found = NULL;
	guint         i;

	if( y < y0 || y > y0 + SLIDE_H + GAP + TITLES_H + GAP + CLIP_H + 2 )
		return( NULL );
	bl = blocks_build( &total );
	for( i = 0; i < bl->len && ! found; i++ )
	{
		Block *b = &g_array_index( bl, Block, i );
		gdouble xs = PAD_L + b->t_still * pps, ws = MAX( 6, b->d_still * pps );

		if( x >= xs && x <= xs + ws && b->s->video_path && b->s->video_has_audio && b->s->video_keep_audio )
			found = b->s;
	}
	g_array_free( bl, TRUE );
	return( found );
}

/* ---- right click on the ruler: markers ------------------------------------- */

static gint mk_idx = -1;
static gdouble mk_t = 0;

static void
mk_closed( GtkPopover *p, gpointer d )
{
	(void)d;
	gtk_widget_unparent( GTK_WIDGET( p ) );
	gtk_widget_queue_draw( tl_area );
}

static void
mk_name_changed( GtkEditable *e, gpointer d )
{
	(void)d;
	if( markers && mk_idx >= 0 && mk_idx < (gint)markers->len )
	{
		Marker *m = &g_array_index( markers, Marker, mk_idx );
		g_free( m->name );
		m->name = g_strdup( gtk_editable_get_text( e ) );
		img_taint_project( G );
		gtk_widget_queue_draw( tl_area );
	}
}

static void
mk_delete( GtkButton *b, gpointer pop )
{
	(void)b;
	marker_remove( mk_idx );
	mk_idx = -1;
	img_taint_project( G );
	gtk_popover_popdown( GTK_POPOVER( pop ) );
}

static void
mk_goto( GtkButton *b, gpointer pop )
{
	(void)b;
	if( markers && mk_idx >= 0 && mk_idx < (gint)markers->len )
	{
		seek_grid = 100;
		seek_to( g_array_index( markers, Marker, mk_idx ).t );
		seek_grid = 20;
	}
	gtk_popover_popdown( GTK_POPOVER( pop ) );
}

static void
mk_add( GtkButton *b, gpointer pop )
{
	(void)b;
	marker_add( mk_t, NULL );
	img_taint_project( G );
	tl_message( _("Marker added. Right-click it on the ruler to rename or delete it; Ctrl+Left/Right jumps between markers.") );
	gtk_popover_popdown( GTK_POPOVER( pop ) );
}

static void
marker_popup( gdouble x, gdouble y )
{
	GtkWidget *pop = gtk_popover_new(), *box = gtk_box_new( GTK_ORIENTATION_VERTICAL, 6 ), *w;
	GdkRectangle rc = { (gint)x, (gint)y, 1, 1 };

	mk_t = snap_time( x2t( x ), -1, TRUE );
	snap_line = -1;
	mk_idx = marker_near( x2t( x ), 6.0 / pps );
	gtk_widget_set_margin_top( box, 8 ); gtk_widget_set_margin_bottom( box, 8 );
	gtk_widget_set_margin_start( box, 10 ); gtk_widget_set_margin_end( box, 10 );
	if( mk_idx >= 0 )
	{
		Marker *m = &g_array_index( markers, Marker, mk_idx );
		gchar  *lab = g_strdup_printf( _("Marker at %d:%05.2f"), (gint)m->t / 60, m->t - 60 * ( (gint)m->t / 60 ) );

		w = gtk_label_new( lab );
		g_free( lab );
		gtk_widget_add_css_class( w, "heading" );
		gtk_box_append( GTK_BOX( box ), w );
		w = gtk_entry_new();
		gtk_editable_set_text( GTK_EDITABLE( w ), m->name ? m->name : "" );
		gtk_widget_set_tooltip_text( w, _("Name shown on the ruler") );
		g_signal_connect( w, "changed", G_CALLBACK( mk_name_changed ), NULL );
		gtk_box_append( GTK_BOX( box ), w );
		w = gtk_button_new_with_label( _("Go to marker") );
		g_signal_connect( w, "clicked", G_CALLBACK( mk_goto ), pop );
		gtk_box_append( GTK_BOX( box ), w );
		w = gtk_button_new_with_label( _("Delete marker") );
		g_signal_connect( w, "clicked", G_CALLBACK( mk_delete ), pop );
		gtk_box_append( GTK_BOX( box ), w );
	}
	else
	{
		w = gtk_button_new_with_label( _("Add marker here (G)") );
		g_signal_connect( w, "clicked", G_CALLBACK( mk_add ), pop );
		gtk_box_append( GTK_BOX( box ), w );
	}
	gtk_popover_set_child( GTK_POPOVER( pop ), box );
	gtk_widget_set_parent( pop, tl_area );
	gtk_popover_set_pointing_to( GTK_POPOVER( pop ), &rc );
	g_signal_connect( pop, "closed", G_CALLBACK( mk_closed ), NULL );
	gtk_popover_popup( GTK_POPOVER( pop ) );
}

/* ---- right click on T1 / T2: add, duplicate or delete a title ---------------- */

static gint    tp_layer = -1, tp_lane = 0;
static gdouble tp_t = 0;
static GtkWidget *tp_dd = NULL;

static void
tp_add( GtkButton *b, gpointer pop )
{
	(void)b;
	title_add_at( tp_t, tp_lane, (gint)gtk_drop_down_get_selected( GTK_DROP_DOWN( tp_dd ) ) + 1 );
	gtk_popover_popdown( GTK_POPOVER( pop ) );
}

static void
tp_dup( GtkButton *b, gpointer pop )
{
	ImgLayer *l = img_layer_nth( tp_layer );
	(void)b;
	if( l )
		title_pick( img_layer_duplicate( G, tp_layer, l->start + l->dur ) );
	gtk_popover_popdown( GTK_POPOVER( pop ) );
}

static void
tp_del( GtkButton *b, gpointer pop )
{
	(void)b;
	img_layer_remove( G, tp_layer );
	tl_message( _("Title removed.") );
	gtk_popover_popdown( GTK_POPOVER( pop ) );
}

static void
title_popup( gdouble x, gdouble y )
{
	GtkWidget *pop = gtk_popover_new(), *box = gtk_box_new( GTK_ORIENTATION_VERTICAL, 6 ), *w;
	GdkRectangle rc = { (gint)x, (gint)y, 1, 1 };
	gint zone, row = row_at( y );

	tp_layer = layer_hit( x, y, &zone );
	tp_lane = row == ROW_TITLE2 ? 1 : 0;
	tp_t = snap_time( x2t( x ), -1, TRUE );
	snap_line = -1;
	gtk_widget_set_margin_top( box, 8 ); gtk_widget_set_margin_bottom( box, 8 );
	gtk_widget_set_margin_start( box, 10 ); gtk_widget_set_margin_end( box, 10 );
	if( row_locked( row ) )
	{
		tl_message( _("This row is locked (padlock on the left).") );
		g_object_ref_sink( pop );
		g_object_unref( pop );
		return;
	}
	if( tp_layer >= 0 )
	{
		title_pick( tp_layer );
		w = gtk_label_new( img_layer_label( img_layer_nth( tp_layer ) ) );
		gtk_widget_add_css_class( w, "heading" );
		gtk_box_append( GTK_BOX( box ), w );
		w = gtk_button_new_with_label( _("Duplicate (right after it)") );
		g_signal_connect( w, "clicked", G_CALLBACK( tp_dup ), pop );
		gtk_box_append( GTK_BOX( box ), w );
		w = gtk_button_new_with_label( _("Delete title") );
		g_signal_connect( w, "clicked", G_CALLBACK( tp_del ), pop );
		gtk_box_append( GTK_BOX( box ), w );
	}
	else
	{
		GtkStringList *sl = gtk_string_list_new( NULL );
		gint i;

		for( i = 1; i <= img_template_count(); i++ )
			gtk_string_list_append( sl, img_template_name( i ) );
		w = gtk_label_new( _("New title here") );
		gtk_widget_add_css_class( w, "heading" );
		gtk_box_append( GTK_BOX( box ), w );
		tp_dd = gtk_drop_down_new( G_LIST_MODEL( sl ), NULL );
		gtk_drop_down_set_selected( GTK_DROP_DOWN( tp_dd ), 3 );   /* lower third */
		gtk_box_append( GTK_BOX( box ), tp_dd );
		w = gtk_button_new_with_label( _("Add title") );
		gtk_widget_add_css_class( w, "suggested-action" );
		g_signal_connect( w, "clicked", G_CALLBACK( tp_add ), pop );
		gtk_box_append( GTK_BOX( box ), w );
	}
	gtk_popover_set_child( GTK_POPOVER( pop ), box );
	gtk_widget_set_parent( pop, tl_area );
	gtk_popover_set_pointing_to( GTK_POPOVER( pop ), &rc );
	g_signal_connect( pop, "closed", G_CALLBACK( mk_closed ), NULL );
	gtk_popover_popup( GTK_POPOVER( pop ) );
}

static void
right_click_cb( GtkGestureClick *g, gint n, gdouble x, gdouble y, gpointer d )
{
	gint zone, mi;
	(void)g; (void)n; (void)d;

	if( y < TOP_PAD + RULER_H + 2 )
	{
		marker_popup( x, y );
		return;
	}
	if( IS_TITLE_ROW( row_at( y ) ) )
	{
		title_popup( x, y );
		return;
	}
	mi = music_hit( x, y, &zone );
	if( mi >= 0 )
	{
		if( track_locked( mi ) )
			tl_message( _("This row is locked (padlock on the left).") );
		else
			fx_popup( mi, x, y );
	}
	else
	{
		slide_struct *c = clip_hit( x, y );

		if( c && row_locked( ROW_CLIP ) )
			tl_message( _("This row is locked (padlock on the left).") );
		else if( c )
			fx_popup_full( -1, c, x, y );
	}
}

static void
click_cb( GtkGestureClick *g, gint n, gdouble x, gdouble y, gpointer d )
{
	gint mz, mi;
	gdouble tot_dummy;
	(void)g; (void)d;

	if( n != 2 )
		return;
	{
		gint tz, row = row_at( y );
		(void)tot_dummy;
		if( ( row == ROW_TITLE || row == ROW_TITLE2 ) && layer_hit( x, y, &tz ) < 0 && tool == TOOL_SELECT && ! row_locked( row ) )
		{
			/* double click on an empty spot of T1 / T2: a new title there */
			title_add_at( snap_time( x2t( x ), -1, TRUE ), row == ROW_TITLE2 ? 1 : 0, 4 );
			snap_line = -1;
			return;
		}
	}
	mi = music_hit( x, y, &mz );
	if( mi >= 0 && tool == TOOL_SELECT && ! track_locked( mi ) )
	{
		img_music_set_track( G, mi, FALSE, 0, 0, 0 );   /* back to automatic */
		drag_kind = D_NONE; drag_index = -1;
		gtk_widget_queue_draw( tl_area );
	}
}

static void
set_zoom( gdouble p )
{
	GtkAdjustment *adj = gtk_scrolled_window_get_hadjustment( GTK_SCROLLED_WINDOW( tl_scroll ) );
	gdouble centre_t;

	p = CLAMP( p, 6, 240 );
	centre_t = ( gtk_adjustment_get_value( adj ) + gtk_adjustment_get_page_size( adj ) / 2 - PAD_L ) / pps;
	pps = p;
	if( tl_zoom && fabs( gtk_range_get_value( GTK_RANGE( tl_zoom ) ) - p ) > 0.5 )
		gtk_range_set_value( GTK_RANGE( tl_zoom ), p );
	{
		GArray *b; gdouble total;
		b = blocks_build( &total );
		update_size( total );
		g_array_free( b, TRUE );
	}
	gtk_adjustment_set_value( adj, MAX( 0, PAD_L + centre_t * pps - gtk_adjustment_get_page_size( adj ) / 2 ) );
	gtk_widget_queue_draw( tl_area );
}

static gboolean
scroll_cb( GtkEventControllerScroll *c, gdouble dx, gdouble dy, gpointer d )
{
	GdkModifierType st = gtk_event_controller_get_current_event_state( GTK_EVENT_CONTROLLER( c ) );
	GtkAdjustment *adj = gtk_scrolled_window_get_hadjustment( GTK_SCROLLED_WINDOW( tl_scroll ) );
	(void)d;

	if( st & GDK_CONTROL_MASK )
	{
		set_zoom( pps * ( dy < 0 ? 1.15 : 1 / 1.15 ) );
		return( TRUE );
	}
	gtk_adjustment_set_value( adj, gtk_adjustment_get_value( adj ) + ( dy + dx ) * 60 );
	return( TRUE );
}

static void
zoom_changed( GtkRange *r, gpointer d )
{
	(void)d;
	set_zoom( gtk_range_get_value( r ) );
}

static void
fit_clicked( GtkButton *b, gpointer d )
{
	GArray *a; gdouble total;
	gdouble avail = gtk_widget_get_width( tl_scroll ) - PAD_L * 2 - 20;
	(void)b; (void)d;

	a = blocks_build( &total );
	g_array_free( a, TRUE );
	total = MAX( total, music_total() );
	if( total > 0 && avail > 100 )
		set_zoom( avail / total );
}

/* ---- track headers (Kdenlive style): name, mute and lock of each row -------- */

#define HEAD_W 150

static gboolean
row_has_sound( gint row )
{
	return( row == ROW_CLIP || IS_MUSIC_ROW( row ) );
}

static gboolean
row_muted( gint row )
{
	if( row == ROW_CLIP )
		return( G->tl_mute_clips );
	if( IS_MUSIC_ROW( row ) )
		return( ( G->tl_mute_lanes & ( 1 << ( row - ROW_MUSIC0 ) ) ) != 0 );
	return( FALSE );
}

static void
head_rects( gint row, GdkRectangle *mute, GdkRectangle *lock )
{
	gdouble y, h;
	gint    sz, cy;

	row_band( row, &y, &h );
	sz = (gint)MIN( 16, h + 2 );
	cy = (gint)( y + h / 2 - sz / 2.0 );
	lock->x = HEAD_W - 4 - sz; lock->y = cy; lock->width = sz; lock->height = sz;
	mute->x = lock->x - sz - 6; mute->y = cy; mute->width = row_has_sound( row ) ? sz : 0; mute->height = sz;
}

static void
draw_lock( cairo_t *cr, GdkRectangle *r, gboolean on, GdkRGBA *fg )
{
	gdouble s = r->width, x = r->x, y = r->y;

	cairo_save( cr );
	if( on )
		cairo_set_source_rgba( cr, 1, 0.75, 0.25, 1 );
	else
		cairo_set_source_rgba( cr, fg->red, fg->green, fg->blue, 0.35 );
	cairo_set_line_width( cr, MAX( 1.2, s * 0.12 ) );
	/* shackle: closed when locked, lifted when open */
	cairo_new_sub_path( cr );
	cairo_arc( cr, x + s / 2, y + s * ( on ? 0.42 : 0.32 ), s * 0.22, G_PI, 2 * G_PI );
	cairo_line_to( cr, x + s * 0.72, y + s * 0.5 );
	cairo_move_to( cr, x + s * 0.28, y + s * ( on ? 0.42 : 0.32 ) );
	cairo_line_to( cr, x + s * 0.28, y + s * ( on ? 0.5 : 0.36 ) );
	cairo_stroke( cr );
	rrect( cr, x + s * 0.16, y + s * 0.48, s * 0.68, s * 0.46, s * 0.08 );
	cairo_fill( cr );
	cairo_restore( cr );
}

static void
draw_speaker( cairo_t *cr, GdkRectangle *r, gboolean muted, GdkRGBA *fg )
{
	gdouble s = r->width, x = r->x, y = r->y;

	cairo_save( cr );
	if( muted )
		cairo_set_source_rgba( cr, 1, 0.35, 0.4, 1 );
	else
		cairo_set_source_rgba( cr, fg->red, fg->green, fg->blue, 0.8 );
	cairo_move_to( cr, x + s * 0.08, y + s * 0.36 );
	cairo_line_to( cr, x + s * 0.28, y + s * 0.36 );
	cairo_line_to( cr, x + s * 0.52, y + s * 0.12 );
	cairo_line_to( cr, x + s * 0.52, y + s * 0.88 );
	cairo_line_to( cr, x + s * 0.28, y + s * 0.64 );
	cairo_line_to( cr, x + s * 0.08, y + s * 0.64 );
	cairo_close_path( cr );
	cairo_fill( cr );
	cairo_set_line_width( cr, MAX( 1.2, s * 0.1 ) );
	if( muted )
	{
		cairo_move_to( cr, x + s * 0.64, y + s * 0.34 );
		cairo_line_to( cr, x + s * 0.94, y + s * 0.66 );
		cairo_move_to( cr, x + s * 0.94, y + s * 0.34 );
		cairo_line_to( cr, x + s * 0.64, y + s * 0.66 );
	}
	else
	{
		cairo_arc( cr, x + s * 0.5, y + s * 0.5, s * 0.22, -0.9, 0.9 );
		cairo_new_sub_path( cr );
		cairo_arc( cr, x + s * 0.5, y + s * 0.5, s * 0.40, -0.9, 0.9 );
	}
	cairo_stroke( cr );
	cairo_restore( cr );
}

static const gchar *
row_name( gint row, gchar *buf, gsize n )
{
	switch( row )
	{
		case ROW_SLIDES: return( _("V1  Slides") );
		case ROW_TITLE:  return( _("T1  Titles") );
		case ROW_TITLE2: return( _("T2  Titles") );
		case ROW_CLIP:   return( _("A1  Clip sound") );
		default:
			g_snprintf( buf, n, _("A%d  Music %d"), row - ROW_MUSIC0 + 2, row - ROW_MUSIC0 + 1 );
			return( buf );
	}
}

static void
head_draw( GtkDrawingArea *area, cairo_t *cr, gint w, gint h, gpointer data )
{
	GdkRGBA fg;
	gint    r;
	(void)data; (void)h;

	if( ! G )
		return;
	gtk_widget_get_color( GTK_WIDGET( area ), &fg );
	text_at( cr, tool_name( tool ), 8, TOP_PAD + 5, 10, w - 12, fg.red, fg.green, fg.blue, 0.55, TRUE );
	for( r = 0; r < ROW_N; r++ )
	{
		gdouble y, hh;
		GdkRectangle mr, lr;
		gchar   buf[48];

		row_band( r, &y, &hh );
		head_rects( r, &mr, &lr );
		cairo_set_source_rgba( cr, fg.red, fg.green, fg.blue, row_locked( r ) ? 0.13 : 0.06 );
		rrect( cr, 4, y - ( r == ROW_SLIDES ? 3 : 1 ), w - 6, hh + ( r == ROW_SLIDES ? 6 : 2 ), 6 );
		cairo_fill( cr );
		/* colour tab like the clips of the row */
		switch( r )
		{
			case ROW_SLIDES: cairo_set_source_rgba( cr, 0.80, 0.30, 0.90, 1 ); break;
			case ROW_TITLE:
			case ROW_TITLE2: cairo_set_source_rgba( cr, 0.98, 0.72, 0.18, 1 ); break;
			case ROW_CLIP:   cairo_set_source_rgba( cr, 0.20, 0.80, 0.75, 1 ); break;
			default:         cairo_set_source_rgba( cr, 0.88, 0.25, 0.82, 1 ); break;
		}
		rrect( cr, 6, y + 1, 3, MAX( 4, hh - 2 ), 1.5 );
		cairo_fill( cr );
		text_at( cr, row_name( r, buf, sizeof buf ), 13, y + hh / 2 - 7, 10.5, mr.x - 16 + ( mr.width ? 0 : mr.width + 6 ),
				 fg.red, fg.green, fg.blue, row_muted( r ) ? 0.45 : 0.9, r == ROW_SLIDES );
		if( mr.width )
			draw_speaker( cr, &mr, row_muted( r ), &fg );
		draw_lock( cr, &lr, row_locked( r ), &fg );
	}
}

/* which switch is at x,y: returns the row and sets *what (1 mute, 2 lock) */
static gint
head_hit( gdouble x, gdouble y, gint *what )
{
	gint r;

	*what = 0;
	for( r = 0; r < ROW_N; r++ )
	{
		GdkRectangle mr, lr;

		head_rects( r, &mr, &lr );
		if( x >= lr.x - 3 && x <= lr.x + lr.width + 3 && y >= lr.y - 3 && y <= lr.y + lr.height + 3 )
		{
			*what = 2;
			return( r );
		}
		if( mr.width && x >= mr.x - 3 && x <= mr.x + mr.width + 3 && y >= mr.y - 3 && y <= mr.y + mr.height + 3 )
		{
			*what = 1;
			return( r );
		}
	}
	return( -1 );
}

static void
head_click( GtkGestureClick *g, gint n, gdouble x, gdouble y, gpointer d )
{
	gint what, r = head_hit( x, y, &what );
	gchar buf[48];
	gchar *m;
	(void)g; (void)n; (void)d;

	if( r < 0 )
		return;
	if( what == 1 )
	{
		music_pin_lanes();
		if( r == ROW_CLIP )
			G->tl_mute_clips = ! G->tl_mute_clips;
		else
			G->tl_mute_lanes ^= 1 << ( r - ROW_MUSIC0 );
		m = g_strdup_printf( row_muted( r ) ? _("%s muted (preview and export).") : _("%s plays again."),
							 row_name( r, buf, sizeof buf ) );
	}
	else
	{
		lock_mask ^= 1 << r;
		m = g_strdup_printf( row_locked( r ) ? _("%s locked: it cannot be moved, trimmed or cut.") : _("%s unlocked."),
							 row_name( r, buf, sizeof buf ) );
	}
	tl_message( m );
	g_free( m );
	img_taint_project( G );
	gtk_widget_queue_draw( tl_head );
	gtk_widget_queue_draw( tl_area );
}

static gboolean
head_tooltip( GtkWidget *w, gint x, gint y, gboolean kb, GtkTooltip *tip, gpointer d )
{
	gint what, r = head_hit( x, y, &what );
	(void)w; (void)kb; (void)d;

	if( r < 0 )
		return( FALSE );
	if( what == 1 )
		gtk_tooltip_set_text( tip, row_muted( r ) ? _("Unmute this row") : _("Mute this row (preview and export)") );
	else
		gtk_tooltip_set_text( tip, row_locked( r ) ? _("Unlock this row") : _("Lock this row: no moving, trimming or cutting") );
	return( TRUE );
}

/* ---- saved with the project ------------------------------------------------- */

void
img_timeline_reset( img_window_struct *img )
{
	img_layers_clear();
	img->tl_mute_clips = FALSE;
	img->tl_mute_lanes = 0;
	lock_mask = 0;
	markers_clear();
	cursor_t = -1;
	rng_a = rng_b = -1;
	sel_track = -1;
	if( tl_area )
		gtk_widget_queue_draw( tl_area );
	if( tl_head )
		gtk_widget_queue_draw( tl_head );
}

void
img_timeline_save( img_window_struct *img, GKeyFile *kf )
{
	const gchar *grp = "slideshow settings";

	if( img->tl_mute_clips )
		g_key_file_set_boolean( kf, grp, "timeline mute clips", TRUE );
	if( img->tl_mute_lanes )
		g_key_file_set_integer( kf, grp, "timeline mute lanes", img->tl_mute_lanes );
	if( lock_mask )
		g_key_file_set_integer( kf, grp, "timeline locks", lock_mask );
	if( markers && markers->len )
	{
		gdouble *t = g_new( gdouble, markers->len );
		const gchar **nm = g_new0( const gchar *, markers->len + 1 );
		guint i;

		for( i = 0; i < markers->len; i++ )
		{
			t[i] = g_array_index( markers, Marker, i ).t;
			nm[i] = g_array_index( markers, Marker, i ).name ? g_array_index( markers, Marker, i ).name : "";
		}
		g_key_file_set_double_list( kf, grp, "timeline markers", t, markers->len );
		g_key_file_set_string_list( kf, grp, "timeline marker names", nm, markers->len );
		g_free( t );
		g_free( nm );
	}
}

void
img_timeline_load( img_window_struct *img, GKeyFile *kf )
{
	const gchar *grp = "slideshow settings";
	gsize   n = 0, nn = 0, i;
	gdouble *t;
	gchar  **nm;

	img->tl_mute_clips = g_key_file_get_boolean( kf, grp, "timeline mute clips", NULL );
	img->tl_mute_lanes = g_key_file_get_integer( kf, grp, "timeline mute lanes", NULL ) & ( ( 1 << MUSIC_LANES ) - 1 );
	lock_mask = g_key_file_get_integer( kf, grp, "timeline locks", NULL ) & ( ( 1 << ROW_N ) - 1 );
	markers_clear();
	t = g_key_file_get_double_list( kf, grp, "timeline markers", &n, NULL );
	nm = g_key_file_get_string_list( kf, grp, "timeline marker names", &nn, NULL );
	for( i = 0; t && i < n; i++ )
		marker_add( t[i], ( nm && i < nn ) ? nm[i] : NULL );
	g_free( t );
	g_strfreev( nm );
	if( tl_area )
		gtk_widget_queue_draw( tl_area );
	if( tl_head )
		gtk_widget_queue_draw( tl_head );
}

/* ---- switching -------------------------------------------------------------- */

static GtkWidget *tl_box;

static void
play_time_str( gchar *out, gsize n, gdouble t )
{
	if( t < 0 )
		t = 0;
	g_snprintf( out, n, "%d:%04.1f", (gint)t / 60, t - 60 * ( (gint)t / 60 ) );
}

static void
play_clicked( GtkButton *b, gpointer d )
{
	(void)b; (void)d;
	if( ! G || G->slides_nr == 0 )
		return;
	/* plays with the music, from the marked time (or the selected slide); press again to stop */
	img_start_stop_preview( G->fullscreen_music_preview, G );
}

static void
rewind_clicked( GtkButton *b, gpointer d )
{
	(void)b; (void)d;
	if( ! G || G->preview_is_running )
		return;
	rng_a = rng_b = -1;
	seek_to( 0 );
}


static GtkWidget *pv_play = NULL;

/* Small player symbols drawn with cairo, so they show whatever the icon theme
 * (only play, pause and stop come with GTK itself) */
static void
tl_icon_draw( GtkDrawingArea *a, cairo_t *cr, gint w, gint h, gpointer data )
{
	gint    kind = GPOINTER_TO_INT( data );
	gdouble s = MIN( w, h ), x0 = ( w - s ) / 2.0, y0 = ( h - s ) / 2.0;
	GdkRGBA c;

	gtk_widget_get_color( GTK_WIDGET( a ), &c );
	gdk_cairo_set_source_rgba( cr, &c );
	cairo_translate( cr, x0, y0 );
	cairo_scale( cr, s / 16.0, s / 16.0 );
	switch( kind )
	{
		case IMG_ICON_START:      /* |◀ */
			cairo_rectangle( cr, 3, 3, 2, 10 );
			cairo_move_to( cr, 13, 3 ); cairo_line_to( cr, 13, 13 ); cairo_line_to( cr, 5.5, 8 );
			break;
		case IMG_ICON_BACK:       /* ◀◀ */
			cairo_move_to( cr, 8, 3 ); cairo_line_to( cr, 8, 13 ); cairo_line_to( cr, 1, 8 );
			cairo_move_to( cr, 15, 3 ); cairo_line_to( cr, 15, 13 ); cairo_line_to( cr, 8, 8 );
			break;
		default:                  /* ▶▶ */
			cairo_move_to( cr, 1, 3 ); cairo_line_to( cr, 1, 13 ); cairo_line_to( cr, 8, 8 );
			cairo_move_to( cr, 8, 3 ); cairo_line_to( cr, 8, 13 ); cairo_line_to( cr, 15, 8 );
			break;
	}
	cairo_close_path( cr );
	cairo_fill( cr );
}

GtkWidget *
img_tl_icon_button_new( gint kind )
{
	GtkWidget *b = gtk_button_new(), *d = gtk_drawing_area_new();

	gtk_drawing_area_set_content_width( GTK_DRAWING_AREA( d ), 16 );
	gtk_drawing_area_set_content_height( GTK_DRAWING_AREA( d ), 16 );
	gtk_drawing_area_set_draw_func( GTK_DRAWING_AREA( d ), tl_icon_draw, GINT_TO_POINTER( kind ), NULL );
	gtk_widget_set_halign( d, GTK_ALIGN_CENTER );
	gtk_widget_set_valign( d, GTK_ALIGN_CENTER );
	gtk_button_set_child( GTK_BUTTON( b ), d );
	return( b );
}

void
img_timeline_set_preview_clock( GtkWidget *label )
{
	pv_clock = label;
}

void
img_timeline_set_preview_play( GtkWidget *button )
{
	pv_play = button;
}

static void
update_player( void )
{
	gdouble total, t = -1;
	GArray *bl;
	gchar   a[24], b[24], txt[64];

	if( ! tl_time_lbl && ! pv_clock )
		return;
	bl = blocks_build( &total );
	total = MAX( total, 0 );
	t = playhead( bl );
	g_array_free( bl, TRUE );
	if( t < 0 )
		t = cursor_t >= 0 ? cursor_t : 0;
	play_time_str( a, sizeof a, t );
	play_time_str( b, sizeof b, total );
	g_snprintf( txt, sizeof txt, "%s / %s", a, b );
	if( pv_clock && g_strcmp0( gtk_label_get_text( GTK_LABEL( pv_clock ) ), txt ) )
		gtk_label_set_text( GTK_LABEL( pv_clock ), txt );
	if( pv_play )
	{
		const gchar *icon = G->preview_is_running ? "media-playback-pause-symbolic" : "media-playback-start-symbolic";
		if( g_strcmp0( gtk_button_get_icon_name( GTK_BUTTON( pv_play ) ), icon ) )
			gtk_button_set_icon_name( GTK_BUTTON( pv_play ), icon );
	}
	if( ! tl_time_lbl )
		return;
	if( g_strcmp0( gtk_label_get_text( GTK_LABEL( tl_time_lbl ) ), txt ) )
		gtk_label_set_text( GTK_LABEL( tl_time_lbl ), txt );
	{
		const gchar *want = G->preview_is_running ? "media-playback-pause-symbolic" : "media-playback-start-symbolic";
		if( g_strcmp0( gtk_button_get_icon_name( GTK_BUTTON( tl_play_btn ) ), want ) )
			gtk_button_set_icon_name( GTK_BUTTON( tl_play_btn ), want );
	}
}

static void
dd_setup( GtkSignalListItemFactory *f, GtkListItem *it, gpointer d )
{
	GtkWidget *l = gtk_label_new( NULL );
	(void)f; (void)d;
	gtk_label_set_xalign( GTK_LABEL( l ), 0 );
	gtk_list_item_set_child( it, l );
}

static void
dd_bind( GtkSignalListItemFactory *f, GtkListItem *it, gpointer d )
{
	GtkStringObject *o = gtk_list_item_get_item( it );
	(void)f; (void)d;
	gtk_label_set_text( GTK_LABEL( gtk_list_item_get_child( it ) ), gtk_string_object_get_string( o ) );
}

/* Divider between the preview and this area (main window) */
static GtkWidget *tl_divider = NULL;
static gint       tl_div_user = -1;     /* where the user left it in timeline view */
static gboolean   tl_div_tl = FALSE;

void
img_timeline_set_divider( GtkWidget *paned )
{
	tl_divider = paned;
}

/* Puts the divider so the whole bottom area shows (or where the user left it) */
static gboolean
fit_divider( gpointer d )
{
	gint h, mn = 0, nat = 0, pos;
	(void)d;

	if( ! tl_divider || ! tl_box )
		return( G_SOURCE_REMOVE );
	h = gtk_widget_get_height( tl_divider );
	if( h < 200 )
		return( G_SOURCE_REMOVE );
	gtk_widget_measure( tl_box, GTK_ORIENTATION_VERTICAL, gtk_widget_get_width( tl_box ), &mn, &nat, NULL, NULL );
	if( tl_div_tl && tl_div_user > 0 )
		pos = tl_div_user;
	else
		pos = h - nat - 6;
	gtk_paned_set_position( GTK_PANED( tl_divider ), CLAMP( pos, 160, h - mn - 6 ) );
	return( G_SOURCE_REMOVE );
}

static void
show_timeline( gboolean on )
{
	guint i;

	if( tl_divider && tl_div_tl && ! on )
		tl_div_user = gtk_paned_get_position( GTK_PANED( tl_divider ) );
	tl_div_tl = on;
	g_idle_add( fit_divider, NULL );

	gtk_widget_set_visible( tl_thumbs, ! on );
	for( i = 0; tl_only && i < tl_only->len; i++ )
		gtk_widget_set_visible( g_ptr_array_index( tl_only, i ), on );
	if( on )
		fit_clicked( NULL, NULL );
	gtk_widget_queue_draw( tl_area );
}

static void
toggle_clicked( GtkToggleButton *b, gpointer d )
{
	gboolean on = GPOINTER_TO_INT( d );

	if( ! gtk_toggle_button_get_active( b ) )
		return;
	show_timeline( on );
}

static gboolean
tick_cb( gpointer d )
{
	(void)d;
	if( ! G )
		return( G_SOURCE_CONTINUE );
	if( gtk_widget_get_mapped( tl_row ) &&
		( dirty || G->preview_is_running ) )
	{
		gtk_widget_queue_draw( tl_area );
		if( dirty )
			gtk_widget_queue_draw( tl_head );
		update_player();
		dirty = FALSE;
		pv_clock_t = cursor_t;
	}
	else if( pv_clock && gtk_widget_get_mapped( pv_clock ) &&
			 ( G->preview_is_running || pv_clock_t != cursor_t || dirty ) )
	{
		/* thumbnails view: only the clock under the preview */
		update_player();
		pv_clock_t = cursor_t;
	}
	return( G_SOURCE_CONTINUE );
}

void
img_timeline_refresh( void )
{
	dirty = TRUE;
}

static void
model_changed( GtkTreeModel *m, gpointer a, gpointer b, gpointer c )
{
	(void)m; (void)a; (void)b; (void)c;
	dirty = TRUE;
}

static void
sel_changed( GtkIconView *v, gpointer d )
{
	(void)v; (void)d;
	dirty = TRUE;
}

static gboolean
hide_again( gpointer d )
{
	static gint tries = 0;
	guint i;
	(void)d;

	if( gtk_toggle_button_get_active( (GtkToggleButton *)tl_toggle_tl ) )
		return( G_SOURCE_REMOVE );
	for( i = 0; tl_only && i < tl_only->len; i++ )
		gtk_widget_set_visible( g_ptr_array_index( tl_only, i ), FALSE );
	return( ++tries < 20 ? G_SOURCE_CONTINUE : G_SOURCE_REMOVE );
}

void
img_timeline_attach( img_window_struct *img, GtkWidget *box, GtkWidget *thumbs )
{
	GtkWidget *bar = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 8 );
	GtkWidget *linked = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 0 );
	GtkWidget *fit;
	GtkGesture *drag;
	GtkEventController *mc, *sc;

	G = img;
	tl_thumbs = thumbs;
	tl_box = box;

	/* bar: Thumbnails | Timeline   zoom */
	gtk_widget_add_css_class( linked, "linked" );
	tl_toggle_thumbs = gtk_toggle_button_new_with_label( _("Thumbnails") );
	tl_toggle_tl = gtk_toggle_button_new_with_label( _("Timeline") );
	gtk_toggle_button_set_group( (GtkToggleButton *)tl_toggle_tl, (GtkToggleButton *)tl_toggle_thumbs );
	gtk_toggle_button_set_active( (GtkToggleButton *)tl_toggle_thumbs, TRUE );
	g_signal_connect( tl_toggle_thumbs, "toggled", G_CALLBACK( toggle_clicked ), GINT_TO_POINTER( 0 ) );
	g_signal_connect( tl_toggle_tl, "toggled", G_CALLBACK( toggle_clicked ), GINT_TO_POINTER( 1 ) );
	gtk_box_append( GTK_BOX( linked ), tl_toggle_thumbs );
	gtk_box_append( GTK_BOX( linked ), tl_toggle_tl );
	gtk_box_append( GTK_BOX( bar ), linked );

	tl_rew_btn = img_tl_icon_button_new( IMG_ICON_START );
	gtk_widget_set_tooltip_text( tl_rew_btn, _("Back to the start") );
	g_signal_connect( tl_rew_btn, "clicked", G_CALLBACK( rewind_clicked ), NULL );
	gtk_box_append( GTK_BOX( bar ), tl_rew_btn );
	tl_play_btn = gtk_button_new_from_icon_name( "media-playback-start-symbolic" );
	gtk_widget_set_tooltip_text( tl_play_btn, _("Plays with the music from the marked time (or the selected slide). Click again to pause; Play goes on from there. Keys: Space, K (pause), L (play), J (back 5 s)") );
	g_signal_connect( tl_play_btn, "clicked", G_CALLBACK( play_clicked ), NULL );
	gtk_box_append( GTK_BOX( bar ), tl_play_btn );
	tl_time_lbl = gtk_label_new( "0:00.0 / 0:00.0" );
	gtk_widget_add_css_class( tl_time_lbl, "monospace" );
	gtk_box_append( GTK_BOX( bar ), tl_time_lbl );

	tl_hint = gtk_label_new( _("Click the ruler to mark a time; drag on it to select a part. Split cuts, Delete removes.") );
	gtk_widget_add_css_class( tl_hint, "dim-label" );
	gtk_label_set_ellipsize( GTK_LABEL( tl_hint ), PANGO_ELLIPSIZE_END );
	gtk_widget_set_hexpand( tl_hint, TRUE );
	gtk_label_set_xalign( GTK_LABEL( tl_hint ), 0 );
	gtk_box_append( GTK_BOX( bar ), tl_hint );

	{
		/* Kdenlive editing tools */
		const gchar *names[TOOL_N + 1];
		gint k;

		for( k = 0; k < TOOL_N; k++ )
			names[k] = tool_name( k );
		names[TOOL_N] = NULL;
		tl_tool_dd = gtk_drop_down_new_from_strings( names );
		{
			/* plain labels in the button (the default factory also shows a check mark there) */
			GtkListItemFactory *f = gtk_signal_list_item_factory_new();
			g_signal_connect( f, "setup", G_CALLBACK( dd_setup ), NULL );
			g_signal_connect( f, "bind", G_CALLBACK( dd_bind ), NULL );
			gtk_drop_down_set_factory( GTK_DROP_DOWN( tl_tool_dd ), f );
			g_object_unref( f );
		}
		gtk_widget_set_tooltip_text( tl_tool_dd, _("Editing tool, as in Kdenlive. Select: move and trim. Range: select a part. "
												   "Razor (X): cut where you click. Spacer (M): push the music after a point. "
												   "Ripple: trims move what comes after. Roll: move a cut between two parts. "
												   "Slip: change which part of a clip or song plays. Esc: back to Select.") );
		g_signal_connect( tl_tool_dd, "notify::selected", G_CALLBACK( tool_dd_changed ), NULL );
		gtk_box_append( GTK_BOX( bar ), tl_tool_dd );
	}
	tl_split_btn = gtk_button_new_with_label( _("Split") );
	gtk_widget_set_tooltip_text( tl_split_btn, _("Cut the music or video clip at the marked time (click the ruler first). Key: S") );
	g_signal_connect( tl_split_btn, "clicked", G_CALLBACK( split_clicked ), NULL );
	gtk_box_append( GTK_BOX( bar ), tl_split_btn );
	tl_del_btn = gtk_button_new_with_label( _("Delete") );
	gtk_widget_set_tooltip_text( tl_del_btn, _("Delete the selected music part, or else the selected slides. Key: Delete") );
	g_signal_connect( tl_del_btn, "clicked", G_CALLBACK( delete_clicked ), NULL );
	gtk_widget_set_sensitive( tl_del_btn, FALSE );
	gtk_box_append( GTK_BOX( bar ), tl_del_btn );

	tl_snap_btn = gtk_toggle_button_new_with_label( _("Snap") );
	gtk_toggle_button_set_active( GTK_TOGGLE_BUTTON( tl_snap_btn ), snap_on );
	gtk_widget_set_tooltip_text( tl_snap_btn, _("Magnet: when you drag, edges stick to slide edges, music, markers and the marked time") );
	g_signal_connect( tl_snap_btn, "toggled", G_CALLBACK( snap_toggled ), NULL );
	gtk_box_append( GTK_BOX( bar ), tl_snap_btn );
	tl_mark_btn = gtk_button_new_with_label( _("Marker") );
	gtk_widget_set_tooltip_text( tl_mark_btn, _("Add or remove a marker at the marked time. Key: G. Ctrl+Left/Right jump between markers; right-click a marker on the ruler to rename it") );
	g_signal_connect( tl_mark_btn, "clicked", G_CALLBACK( marker_clicked ), NULL );
	gtk_box_append( GTK_BOX( bar ), tl_mark_btn );

	tl_zoom = gtk_scale_new_with_range( GTK_ORIENTATION_HORIZONTAL, 6, 240, 2 );
	gtk_scale_set_draw_value( GTK_SCALE( tl_zoom ), FALSE );
	gtk_range_set_value( GTK_RANGE( tl_zoom ), pps );
	gtk_widget_set_size_request( tl_zoom, 140, -1 );
	g_signal_connect( tl_zoom, "value-changed", G_CALLBACK( zoom_changed ), NULL );
	fit = gtk_button_new_with_label( _("Fit") );
	tl_fit = fit;
	g_signal_connect( fit, "clicked", G_CALLBACK( fit_clicked ), NULL );
	gtk_box_append( GTK_BOX( bar ), tl_zoom );
	gtk_box_append( GTK_BOX( bar ), fit );
	gtk_widget_set_margin_start( bar, 6 );
	gtk_widget_set_margin_end( bar, 6 );
	gtk_widget_set_margin_top( bar, 4 );
	gtk_widget_set_margin_bottom( bar, 2 );

	/* drawing area */
	tl_area = gtk_drawing_area_new();
	gtk_drawing_area_set_content_height( GTK_DRAWING_AREA( tl_area ), LANE_TOTAL );
	gtk_drawing_area_set_content_width( GTK_DRAWING_AREA( tl_area ), 800 );
	gtk_drawing_area_set_draw_func( GTK_DRAWING_AREA( tl_area ), draw_cb, NULL, NULL );
	gtk_widget_set_focusable( tl_area, TRUE );

	drag = gtk_gesture_drag_new();
	g_signal_connect( drag, "drag-begin", G_CALLBACK( drag_begin_cb ), NULL );
	g_signal_connect( drag, "drag-update", G_CALLBACK( drag_update_cb ), NULL );
	g_signal_connect( drag, "drag-end", G_CALLBACK( drag_end_cb ), NULL );
	gtk_widget_add_controller( tl_area, GTK_EVENT_CONTROLLER( drag ) );
	{
		GtkGesture *rc = gtk_gesture_click_new();
		gtk_gesture_single_set_button( GTK_GESTURE_SINGLE( rc ), GDK_BUTTON_SECONDARY );
		g_signal_connect( rc, "pressed", G_CALLBACK( right_click_cb ), NULL );
		gtk_widget_add_controller( tl_area, GTK_EVENT_CONTROLLER( rc ) );
	}
	{
		GtkGesture *clk = gtk_gesture_click_new();
		g_signal_connect( clk, "pressed", G_CALLBACK( click_cb ), NULL );
		gtk_widget_add_controller( tl_area, GTK_EVENT_CONTROLLER( clk ) );
	}
	{
		GtkEventController *kc = gtk_event_controller_key_new();
		g_signal_connect( kc, "key-pressed", G_CALLBACK( key_cb ), NULL );
		gtk_widget_add_controller( tl_area, kc );
	}
	mc = gtk_event_controller_motion_new();
	g_signal_connect( mc, "motion", G_CALLBACK( motion_cb ), NULL );
	g_signal_connect( mc, "leave", G_CALLBACK( leave_cb ), NULL );
	gtk_widget_add_controller( tl_area, mc );
	sc = gtk_event_controller_scroll_new( GTK_EVENT_CONTROLLER_SCROLL_BOTH_AXES );
	gtk_event_controller_set_propagation_phase( sc, GTK_PHASE_CAPTURE );
	g_signal_connect( sc, "scroll", G_CALLBACK( scroll_cb ), NULL );
	gtk_widget_add_controller( tl_area, sc );
	{
		/* files from the Media panel or the file manager */
		GtkDropTarget *dt = gtk_drop_target_new( GDK_TYPE_FILE_LIST, GDK_ACTION_COPY | GDK_ACTION_MOVE | GDK_ACTION_LINK );
		g_signal_connect( dt, "motion", G_CALLBACK( tl_drop_motion ), NULL );
		g_signal_connect( dt, "leave", G_CALLBACK( tl_drop_leave ), NULL );
		g_signal_connect( dt, "drop", G_CALLBACK( tl_drop ), NULL );
		gtk_widget_add_controller( tl_area, GTK_EVENT_CONTROLLER( dt ) );
	}

	tl_scroll = gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy( GTK_SCROLLED_WINDOW( tl_scroll ), GTK_POLICY_AUTOMATIC, GTK_POLICY_NEVER );
	gtk_scrolled_window_set_child( GTK_SCROLLED_WINDOW( tl_scroll ), tl_area );
	/* A click gives the timeline the keyboard focus; the viewport must not
	 * scroll back to the start for that, or a title being dragged would go
	 * along with it (to 0:00) */
	{
		GtkWidget *vp = gtk_scrolled_window_get_child( GTK_SCROLLED_WINDOW( tl_scroll ) );
		if( GTK_IS_VIEWPORT( vp ) )
			gtk_viewport_set_scroll_to_focus( GTK_VIEWPORT( vp ), FALSE );
	}
	gtk_widget_set_size_request( tl_scroll, -1, LANE_TOTAL + 14 );
	gtk_widget_set_hexpand( tl_scroll, TRUE );

	/* track headers on the left, as in Kdenlive */
	tl_head = gtk_drawing_area_new();
	gtk_drawing_area_set_content_width( GTK_DRAWING_AREA( tl_head ), HEAD_W );
	gtk_drawing_area_set_content_height( GTK_DRAWING_AREA( tl_head ), LANE_TOTAL );
	gtk_widget_set_valign( tl_head, GTK_ALIGN_START );
	gtk_drawing_area_set_draw_func( GTK_DRAWING_AREA( tl_head ), head_draw, NULL, NULL );
	gtk_widget_set_has_tooltip( tl_head, TRUE );
	g_signal_connect( tl_head, "query-tooltip", G_CALLBACK( head_tooltip ), NULL );
	{
		GtkGesture *hc = gtk_gesture_click_new();
		g_signal_connect( hc, "pressed", G_CALLBACK( head_click ), NULL );
		gtk_widget_add_controller( tl_head, GTK_EVENT_CONTROLLER( hc ) );
	}
	tl_row = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 0 );
	tl_vs = gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy( GTK_SCROLLED_WINDOW( tl_vs ), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC );
	gtk_scrolled_window_set_propagate_natural_height( GTK_SCROLLED_WINDOW( tl_vs ), TRUE );
	gtk_scrolled_window_set_min_content_height( GTK_SCROLLED_WINDOW( tl_vs ), 90 );
	gtk_widget_set_vexpand( tl_vs, TRUE );
	gtk_scrolled_window_set_child( GTK_SCROLLED_WINDOW( tl_vs ), tl_row );
	{
		GtkWidget *vp = gtk_scrolled_window_get_child( GTK_SCROLLED_WINDOW( tl_vs ) );
		if( GTK_IS_VIEWPORT( vp ) )
			gtk_viewport_set_scroll_to_focus( GTK_VIEWPORT( vp ), FALSE );
	}
	gtk_box_append( GTK_BOX( tl_row ), tl_head );
	gtk_box_append( GTK_BOX( tl_row ), tl_scroll );

	tl_only = g_ptr_array_new();
	g_ptr_array_add( tl_only, tl_vs );
	g_ptr_array_add( tl_only, tl_zoom );
	g_ptr_array_add( tl_only, tl_fit );
	g_ptr_array_add( tl_only, tl_split_btn );
	g_ptr_array_add( tl_only, tl_del_btn );
	g_ptr_array_add( tl_only, tl_hint );
	g_ptr_array_add( tl_only, tl_play_btn );
	g_ptr_array_add( tl_only, tl_rew_btn );
	g_ptr_array_add( tl_only, tl_time_lbl );
	g_ptr_array_add( tl_only, tl_tool_dd );
	g_ptr_array_add( tl_only, tl_snap_btn );
	g_ptr_array_add( tl_only, tl_mark_btn );
	{
		guint i;
		for( i = 0; i < tl_only->len; i++ )
			gtk_widget_set_visible( g_ptr_array_index( tl_only, i ), FALSE );
	}
	/* the window may show every widget later: hide again once it is up */
	g_idle_add( hide_again, NULL );

	gtk_box_prepend( GTK_BOX( box ), bar );
	/* the tracks scroll up and down together with their headers when the area
	 * is made smaller with the divider above it */
	gtk_box_append( GTK_BOX( box ), tl_vs );

	g_signal_connect( img->thumbnail_model, "row-inserted", G_CALLBACK( model_changed ), NULL );
	g_signal_connect( img->thumbnail_model, "row-deleted", G_CALLBACK( model_changed ), NULL );
	g_signal_connect( img->thumbnail_model, "row-changed", G_CALLBACK( model_changed ), NULL );
	g_signal_connect( img->thumbnail_model, "rows-reordered", G_CALLBACK( model_changed ), NULL );
	g_signal_connect( img->music_file_liststore, "row-inserted", G_CALLBACK( model_changed ), NULL );
	g_signal_connect( img->music_file_liststore, "row-deleted", G_CALLBACK( model_changed ), NULL );
	g_signal_connect( img->music_file_liststore, "row-changed", G_CALLBACK( model_changed ), NULL );
	g_signal_connect( img->thumbnail_iconview, "selection-changed", G_CALLBACK( sel_changed ), NULL );
	tick_id = g_timeout_add( 80, tick_cb, NULL );
}

/* Full screen shows only the preview: hide the whole bottom area and bring
 * back the right view (thumbnails or timeline) afterwards. */
void
img_timeline_set_fullscreen( gboolean fs )
{
	if( ! tl_box )
		return;
	gtk_widget_set_visible( tl_box, ! fs );
	if( ! fs )
		show_timeline( gtk_toggle_button_get_active( (GtkToggleButton *)tl_toggle_tl ) );
}

/* The marked zone (I/O keys or a stretch dragged on the ruler) */
gboolean
img_timeline_zone( gdouble *a, gdouble *b )
{
	if( rng_a < 0 || rng_b < rng_a + 0.1 )
		return( FALSE );
	*a = rng_a;
	*b = rng_b;
	return( TRUE );
}
