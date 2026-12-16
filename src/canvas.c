/*
 *  Copyright (c) 2026 Photeko contributors
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 */

/* Direct editing in the preview: move texts and logos by dragging them,
 * resize them by a corner, with snapping to the edges and the centre. */

#include <math.h>
#include "canvas.h"
#include "template.h"
#include "logos.h"
#include "brand.h"
#include "callbacks.h"
#include "support.h"

#define HANDLE   9.0      /* size of a corner handle, pixels */
#define SNAP     8.0      /* snapping distance, pixels */

typedef struct
{
	ImgCanvasKind kind;
	gint          index;
	gdouble       x, y, w, h;
	gboolean      resizable;
} Hit;

static GArray   *hits = NULL;           /* of Hit, in drawing order */
static gboolean  collecting = FALSE;
static gdouble   area_w = 1, area_h = 1;

static ImgCanvasKind sel_kind = IMG_CANVAS_NONE;
static gint          sel_index = -1;

/* the drag in progress */
static gboolean  dragging = FALSE;
static gint      drag_handle = -1;      /* -1 move, 0..3 corner (TL, TR, BL, BR) */
static Hit       r0;                    /* where the item was when the drag began */
static gdouble   p0a, p0b, p0c;         /* its own values at that moment */
static gdouble   guide_x = -1, guide_y = -1;
static gboolean  moved = FALSE;

/* ---- collecting ----------------------------------------------------------- */

void
img_canvas_begin( gint w, gint h )
{
	if( ! hits )
		hits = g_array_new( FALSE, FALSE, sizeof( Hit ) );
	g_array_set_size( hits, 0 );
	area_w = MAX( 1, w );
	area_h = MAX( 1, h );
	collecting = TRUE;
}

gboolean
img_canvas_collecting( void )
{
	return( collecting );
}

void
img_canvas_add( ImgCanvasKind kind, gint index, gdouble x, gdouble y,
				gdouble w, gdouble h, gboolean resizable )
{
	Hit t;

	if( ! collecting || w <= 0 || h <= 0 )
		return;
	t.kind = kind;
	t.index = index;
	t.x = x; t.y = y; t.w = w; t.h = h;
	t.resizable = resizable;
	g_array_append_val( hits, t );
}

static Hit *
find( ImgCanvasKind kind, gint index )
{
	guint i;

	for( i = 0; hits && i < hits->len; i++ )
	{
		Hit *t = &g_array_index( hits, Hit, i );
		if( t->kind == kind && t->index == index )
			return( t );
	}
	return( NULL );
}

static void
corner( const Hit *t, gint c, gdouble *x, gdouble *y )
{
	*x = ( c & 1 ) ? t->x + t->w : t->x;
	*y = ( c & 2 ) ? t->y + t->h : t->y;
}

void
img_canvas_end( cairo_t *cr )
{
	Hit *t;
	gint c;

	collecting = FALSE;
	if( sel_kind == IMG_CANVAS_NONE || ! ( t = find( sel_kind, sel_index ) ) )
		return;

	cairo_save( cr );
	/* guides of the snapping */
	if( dragging && ( guide_x >= 0 || guide_y >= 0 ) )
	{
		static const double dash[] = { 6, 4 };
		cairo_set_source_rgba( cr, 1.0, 0.25, 0.75, 0.9 );
		cairo_set_line_width( cr, 1.0 );
		cairo_set_dash( cr, dash, 2, 0 );
		if( guide_x >= 0 )
		{
			cairo_move_to( cr, floor( guide_x ) + 0.5, 0 );
			cairo_line_to( cr, floor( guide_x ) + 0.5, area_h );
		}
		if( guide_y >= 0 )
		{
			cairo_move_to( cr, 0, floor( guide_y ) + 0.5 );
			cairo_line_to( cr, area_w, floor( guide_y ) + 0.5 );
		}
		cairo_stroke( cr );
		cairo_set_dash( cr, NULL, 0, 0 );
	}
	/* the frame: dark under light, visible on any picture */
	cairo_rectangle( cr, floor( t->x ) - 0.5, floor( t->y ) - 0.5, ceil( t->w ) + 1, ceil( t->h ) + 1 );
	cairo_set_line_width( cr, 3 );
	cairo_set_source_rgba( cr, 0, 0, 0, 0.55 );
	cairo_stroke_preserve( cr );
	cairo_set_line_width( cr, 1 );
	cairo_set_source_rgb( cr, 0.35, 0.75, 1.0 );
	cairo_stroke( cr );
	if( t->resizable )
		for( c = 0; c < 4; c++ )
		{
			gdouble x, y;
			corner( t, c, &x, &y );
			cairo_rectangle( cr, floor( x - HANDLE / 2 ) + 0.5, floor( y - HANDLE / 2 ) + 0.5, HANDLE, HANDLE );
			cairo_set_source_rgb( cr, 1, 1, 1 );
			cairo_fill_preserve( cr );
			cairo_set_source_rgb( cr, 0.1, 0.45, 0.8 );
			cairo_set_line_width( cr, 1.5 );
			cairo_stroke( cr );
		}
	cairo_restore( cr );
}

/* ---- picking -------------------------------------------------------------- */

static gint
handle_at( const Hit *t, gdouble x, gdouble y )
{
	gint c;

	if( ! t || ! t->resizable )
		return( -1 );
	for( c = 0; c < 4; c++ )
	{
		gdouble cx, cy;
		corner( t, c, &cx, &cy );
		if( fabs( x - cx ) <= HANDLE && fabs( y - cy ) <= HANDLE )
			return( c );
	}
	return( -1 );
}

/* The item under the point: the one drawn last (on top) wins */
static Hit *
hit_at( gdouble x, gdouble y )
{
	gint i;

	for( i = (gint)( hits ? hits->len : 0 ) - 1; i >= 0; i-- )
	{
		Hit *t = &g_array_index( hits, Hit, i );
		gdouble pad = MAX( 0, 10 - MIN( t->w, t->h ) / 2 );   /* small items are easier to catch */
		if( x >= t->x - pad && x <= t->x + t->w + pad && y >= t->y - pad && y <= t->y + t->h + pad )
			return( t );
	}
	return( NULL );
}

/* ---- the items ------------------------------------------------------------- */

static slide_struct *
title_slide( gint i )
{
	ImgLayer *l = img_layer_nth( i );
	return( l ? l->s : NULL );
}

static void
read_values( img_window_struct *img, const Hit *t )
{
	slide_struct *s;

	p0a = p0b = p0c = 0;
	switch( t->kind )
	{
		case IMG_CANVAS_TITLE:
			if( ( s = title_slide( t->index ) ) )
			{
				p0a = s->tpl_dx;
				p0b = s->tpl_dy;
				p0c = s->tpl_scale > 0 ? s->tpl_scale : 1.0;
			}
			break;
		case IMG_CANVAS_MARK:
			if( ( s = title_slide( t->index ) ) )
			{
				p0a = s->tpl_mx;
				p0b = s->tpl_my;
			}
			break;
		case IMG_CANVAS_SUBTITLE:
			if( img->current_slide )
			{
				p0a = img->current_slide->posX;
				p0b = img->current_slide->posY;
			}
			break;
		default:
			break;
	}
}

/* Puts the item at rectangle @x, @y, @w (the height follows) */
static void
apply( img_window_struct *img, const Hit *t, gdouble x, gdouble y, gdouble w, gdouble scale )
{
	slide_struct *s;
	gdouble zoom = img->image_area_zoom > 0 ? img->image_area_zoom : 1.0;

	switch( t->kind )
	{
		case IMG_CANVAS_TITLE:
			if( ( s = title_slide( t->index ) ) )
			{
				if( drag_handle < 0 )
				{
					s->tpl_dx = CLAMP( p0a + ( x - r0.x ) / area_w, -0.95, 0.95 );
					s->tpl_dy = CLAMP( p0b + ( y - r0.y ) / area_h, -0.95, 0.95 );
				}
				else
					s->tpl_scale = CLAMP( p0c * scale, 0.5, 2.0 );
			}
			break;
		case IMG_CANVAS_MARK:
			if( ( s = title_slide( t->index ) ) )
			{
				s->tpl_mx = CLAMP( p0a + ( x - r0.x ) / area_w, -0.95, 0.95 );
				s->tpl_my = CLAMP( p0b + ( y - r0.y ) / area_h, -0.95, 0.95 );
			}
			break;
		case IMG_CANVAS_SUBTITLE:
			if( img->current_slide )
			{
				gint nx = (gint)lround( p0a + ( x - r0.x ) / zoom );
				gint ny = (gint)lround( p0b + ( y - r0.y ) / zoom );
				nx = CLAMP( nx, 1, img->video_size[0] );
				ny = CLAMP( ny, 1, img->video_size[1] );
				/* the sliders keep the panel in step (without their own
				 * handler, which would save a step of undo at each move) */
				g_signal_handlers_block_by_func( img->sub_posX, img_text_pos_changed, img );
				g_signal_handlers_block_by_func( img->sub_posY, img_text_pos_changed, img );
				gtk_range_set_value( GTK_RANGE( img->sub_posX ), nx );
				gtk_range_set_value( GTK_RANGE( img->sub_posY ), ny );
				g_signal_handlers_unblock_by_func( img->sub_posX, img_text_pos_changed, img );
				g_signal_handlers_unblock_by_func( img->sub_posY, img_text_pos_changed, img );
				img->current_slide->posX = nx;
				img->current_slide->posY = ny;
			}
			break;
		case IMG_CANVAS_BRAND:
			img_brand_logo_set_rect( area_w, area_h, x, y, w );
			break;
		case IMG_CANVAS_LOGO:
			img_logo_set_rect( t->index, area_w, area_h, x, y, w );
			break;
		default:
			break;
	}
}

static void
announce( img_window_struct *img, const Hit *t )
{
	if( t->kind == IMG_CANVAS_TITLE || t->kind == IMG_CANVAS_MARK )
	{
		if( img_layer_selected() != t->index )
			img_layer_select( img, t->index );
	}
	else if( t->kind == IMG_CANVAS_LOGO )
		img_logos_panel_select( t->index );
}

/* ---- the gesture ------------------------------------------------------------ */

gboolean
img_canvas_press( img_window_struct *img, gdouble x, gdouble y )
{
	Hit *t, *sel;
	gint h;

	dragging = FALSE;
	moved = FALSE;
	guide_x = guide_y = -1;
	if( img->preview_is_running || img->export_is_running )
		return( FALSE );

	/* a corner of the selected item first */
	sel = sel_kind != IMG_CANVAS_NONE ? find( sel_kind, sel_index ) : NULL;
	h = handle_at( sel, x, y );
	t = h >= 0 ? sel : hit_at( x, y );
	if( ! t )
	{
		if( sel_kind != IMG_CANVAS_NONE )
		{
			img_canvas_deselect();
			gtk_widget_queue_draw( img->image_area );
		}
		return( FALSE );
	}
	sel_kind = t->kind;
	sel_index = t->index;
	r0 = *t;
	drag_handle = h;
	read_values( img, t );
	dragging = TRUE;
	gtk_widget_grab_focus( img->image_area );
	announce( img, t );
	gtk_widget_queue_draw( img->image_area );
	return( TRUE );
}

/* Moves a span (start @a, length @len) so that its start, centre or end
 * meets the matching line of the frame: the start the left (or top) margin
 * or edge, the centre the middle, the end the right (or bottom) margin or edge */
static gdouble
snap_axis( gdouble a, gdouble len, gdouble size, gdouble *guide )
{
	gdouble m = size * 0.05;
	struct { gdouble edge, target; } pairs[5] = {
		{ a, m }, { a, 0 }, { a + len / 2, size / 2 }, { a + len, size - m }, { a + len, size }
	};
	gdouble best = SNAP + 1, shift = 0;
	gint i;

	*guide = -1;
	for( i = 0; i < 5; i++ )
	{
		gdouble d = pairs[i].target - pairs[i].edge;
		if( fabs( d ) < best )
		{
			best = fabs( d );
			shift = d;
			*guide = pairs[i].target;
		}
	}
	if( best > SNAP )
	{
		*guide = -1;
		return( a );
	}
	return( a + shift );
}

gboolean
img_canvas_motion( img_window_struct *img, gdouble dx, gdouble dy, GdkModifierType state )
{
	gdouble x, y, w, h, scale = 1.0;

	if( ! dragging )
		return( FALSE );
	if( ! moved && fabs( dx ) < 2 && fabs( dy ) < 2 )
		return( TRUE );
	moved = TRUE;

	if( drag_handle < 0 )
	{
		x = r0.x + dx;
		y = r0.y + dy;
		w = r0.w;
		h = r0.h;
		guide_x = guide_y = -1;
		if( ! ( state & GDK_SHIFT_MASK ) )    /* Shift: no snapping */
		{
			x = snap_axis( x, w, area_w, &guide_x );
			y = snap_axis( y, h, area_h, &guide_y );
		}
	}
	else
	{
		/* the opposite corner stays where it is */
		gdouble ax, ay, cx, cy, vx, vy, len2;

		corner( &r0, 3 - drag_handle, &ax, &ay );
		corner( &r0, drag_handle, &cx, &cy );
		vx = cx - ax;
		vy = cy - ay;
		len2 = vx * vx + vy * vy;
		scale = len2 > 0 ? ( ( cx + dx - ax ) * vx + ( cy + dy - ay ) * vy ) / len2 : 1.0;
		scale = MAX( scale, 12.0 / MAX( 1, MIN( r0.w, r0.h ) ) );
		w = r0.w * scale;
		h = r0.h * scale;
		/* a right handle grows to the right of the fixed (left) corner */
		x = ( drag_handle & 1 ) ? ax : ax - w;
		y = ( drag_handle & 2 ) ? ay : ay - h;
		guide_x = guide_y = -1;
	}
	apply( img, &r0, x, y, w, scale );
	gtk_widget_queue_draw( img->image_area );
	return( TRUE );
}

gboolean
img_canvas_release( img_window_struct *img )
{
	if( ! dragging )
		return( FALSE );
	dragging = FALSE;
	guide_x = guide_y = -1;
	if( moved )
	{
		img_taint_project( img );
		if( r0.kind == IMG_CANVAS_TITLE )
			img_template_ui_update( img );
		else if( r0.kind == IMG_CANVAS_LOGO || r0.kind == IMG_CANVAS_BRAND )
			img_logos_panel_refresh();
	}
	moved = FALSE;
	gtk_widget_queue_draw( img->image_area );
	return( TRUE );
}

void
img_canvas_hover( img_window_struct *img, gdouble x, gdouble y )
{
	static const gchar *last = NULL;
	const gchar *want = NULL;
	Hit *sel = sel_kind != IMG_CANVAS_NONE ? find( sel_kind, sel_index ) : NULL;
	gint h = handle_at( sel, x, y );

	if( img->preview_is_running )
		want = NULL;
	else if( h == 0 || h == 3 )
		want = "nwse-resize";
	else if( h == 1 || h == 2 )
		want = "nesw-resize";
	else if( hit_at( x, y ) )
		want = "move";
	if( want != last )
	{
		gtk_widget_set_cursor_from_name( img->image_area, want );
		last = want;
	}
}

void
img_canvas_select( ImgCanvasKind kind, gint index )
{
	sel_kind = kind;
	sel_index = index;
}

void
img_canvas_deselect( void )
{
	sel_kind = IMG_CANVAS_NONE;
	sel_index = -1;
}

gboolean
img_canvas_selected( ImgCanvasKind *kind, gint *index )
{
	if( kind )
		*kind = sel_kind;
	if( index )
		*index = sel_index;
	return( sel_kind != IMG_CANVAS_NONE );
}

gboolean
img_canvas_key( img_window_struct *img, guint keyval, GdkModifierType state )
{
	Hit *t;
	gdouble step = ( state & GDK_SHIFT_MASK ) ? 10 : 1, dx = 0, dy = 0;

	if( sel_kind == IMG_CANVAS_NONE || ! gtk_widget_has_focus( img->image_area ) ||
		img->preview_is_running || ! ( t = find( sel_kind, sel_index ) ) )
		return( FALSE );
	switch( keyval )
	{
		case GDK_KEY_Left:  dx = -step; break;
		case GDK_KEY_Right: dx = step;  break;
		case GDK_KEY_Up:    dy = -step; break;
		case GDK_KEY_Down:  dy = step;  break;
		case GDK_KEY_Escape:
			img_canvas_deselect();
			gtk_widget_queue_draw( img->image_area );
			return( TRUE );
		case GDK_KEY_Delete:
		case GDK_KEY_BackSpace:
			if( sel_kind == IMG_CANVAS_LOGO )
			{
				img_logo_remove( img, sel_index );
				img_canvas_deselect();
				gtk_widget_queue_draw( img->image_area );
				return( TRUE );
			}
			return( FALSE );
		default:
			return( FALSE );
	}
	r0 = *t;
	drag_handle = -1;
	read_values( img, t );
	apply( img, t, t->x + dx, t->y + dy, t->w, 1.0 );
	img_taint_project( img );
	if( t->kind == IMG_CANVAS_TITLE )
		img_template_ui_update( img );
	gtk_widget_queue_draw( img->image_area );
	return( TRUE );
}
