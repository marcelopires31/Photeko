/*
 * Photeko - slide templates. See template.h
 */
#include <math.h>
#include "brand.h"
#include <string.h>
#include <glib/gi18n.h>
#include <pango/pangocairo.h>
#include "template.h"
#include "canvas.h"
#include "support.h"
#include "gtk4-compat.h"
#include "callbacks.h"
#include "category.h"
#include "video.h"
#include "blur.h"
#include "timeline.h"
#include "festive.h"
#include "musicmix.h"

#define FONT_HEAD    "Anton,Archivo Black,Impact,Liberation Sans Narrow,DejaVu Sans Condensed,Sans Bold"
#define FONT_CAPTION "Archivo Black,Liberation Sans Narrow,Liberation Sans,DejaVu Sans,Sans Bold"
#define FONT_SERIF   "Liberation Serif,DejaVu Serif,Serif Italic"
#define FONT_SMALL   "Liberation Sans,DejaVu Sans,Sans Italic"

typedef struct
{
	const gchar *name;
	gint         cats;          /* IMG_CATM_* masks: where it is offered */
	gdouble      color[3];      /* default accent colour */
	const gchar *sample[4];     /* headline, caption, brand, credit */
} ImgTemplate;

static const ImgTemplate templates[] = {
	{ N_("News post (headline + caption)"), IMG_CATM_SOCIAL, { 1.00, 0.76, 0.04 },
	  { N_("HEADLINE!"), N_("Write the main message of your post here"), N_("YOUR BRAND"), N_("Photo: credit") } },
	{ N_("Centered statement"), IMG_CATM_SOCIAL | IMG_CATM_PERSONAL, { 1.00, 0.76, 0.04 },
	  { N_("BIG STATEMENT"), N_("Short explanation under the statement"), N_("YOUR BRAND"), N_("Source: ...") } },
	{ N_("Quote"), IMG_CATM_ALL, { 1.00, 0.76, 0.04 },
	  { N_("Author name"), N_("Write the quote here"), N_("YOUR BRAND"), N_("Source: ...") } },
	{ N_("Lower third (title bar)"), IMG_CATM_ALL, { 0.10, 0.45, 0.85 },
	  { N_("Title"), N_("Subtitle or description"), N_("YOUR BRAND"), N_("Source: ...") } },
	{ N_("Title card (class, report, thesis)"), IMG_CATM_ACADEMIC | IMG_CATM_PERSONAL, { 0.07, 0.20, 0.45 },
	  { N_("Presentation title"), N_("Subtitle or course name"), N_("Author, 2026"), N_("Source: ...") } },
	{ N_("Date and place (memories, trips)"), IMG_CATM_PERSONAL, { 1.00, 0.76, 0.04 },
	  { N_("DECEMBER 12, 2026"), N_("Place or event"), N_("Family name"), N_("") } },
	{ N_("References and notes (white card)"), IMG_CATM_ACADEMIC, { 0.07, 0.20, 0.45 },
	  { N_("References"), N_("Author, A. (2024). Title of the work. Publisher."), N_("Author, 2026"), N_("Source: ...") } },
	{ N_("Rolling credits (scrolls up)"), IMG_CATM_ALL, { 1.00, 0.76, 0.04 },
	  { N_("Credits"), N_("Direction - Name; Camera - Name; Editing - Name; Music - Name; Thanks to - Name"), N_("YOUR BRAND"), N_("Made with Photeko") } },
	{ N_("Elegant title (serif, thin frame)"), IMG_CATM_ALL, { 0.95, 0.80, 0.45 },
	  { N_("The Title"), N_("A subtitle in italics"), N_("YOUR NAME"), N_("") } },
	{ N_("Colour block title"), IMG_CATM_SOCIAL | IMG_CATM_ACADEMIC, { 0.10, 0.45, 0.85 },
	  { N_("Big title here"), N_("Short description of the content"), N_("YOUR BRAND"), N_("") } },
	{ N_("Minimal title (top corner)"), IMG_CATM_ALL, { 1.00, 0.76, 0.04 },
	  { N_("Title"), N_("Subtitle or date"), N_("BRAND"), N_("Photo: ...") } },
	{ N_("Cinema title (black bars)"), IMG_CATM_ALL, { 0.85, 0.15, 0.15 },
	  { N_("The Title"), N_("A film by ..."), N_("YOUR BRAND"), N_("") } },
	{ N_("Chapter number"), IMG_CATM_ACADEMIC | IMG_CATM_SOCIAL, { 1.00, 0.76, 0.04 },
	  { N_("01"), N_("Chapter or topic title"), N_("YOUR BRAND"), N_("") } },
	{ N_("Sticker (tilted label)"), IMG_CATM_SOCIAL | IMG_CATM_PERSONAL, { 1.00, 0.76, 0.04 },
	  { N_("NEW!"), N_("Short text under the sticker"), N_("YOUR BRAND"), N_("") } },
	{ N_("Polaroid frame"), IMG_CATM_PERSONAL | IMG_CATM_SOCIAL, { 0.30, 0.30, 0.30 },
	  { N_("Best day ever"), N_("Place and date"), N_("YOUR NAME"), N_("") } },
	{ N_("Call to action (button)"), IMG_CATM_SOCIAL, { 0.90, 0.20, 0.30 },
	  { N_("FOLLOW US"), N_("Did you like this content?"), N_("@yourprofile"), N_("") } },
	{ N_("Christmas greeting"), IMG_CATM_ALL, { 1.00, 0.82, 0.35 },
	  { N_("Merry Christmas"), N_("Peace, health and joy to you and your family"), N_("From: The Silva Family"), N_("") } },
	{ N_("New Year greeting"), IMG_CATM_ALL, { 1.00, 0.82, 0.35 },
	  { N_("HAPPY NEW YEAR!"), N_("Wishing you health, peace and prosperity in 2027"), N_("From: The Silva Family"), N_("") } },
	{ N_("Birthday (banner and balloons)"), IMG_CATM_PERSONAL | IMG_CATM_SOCIAL, { 1.00, 0.35, 0.60 },
	  { N_("HAPPY BIRTHDAY!"), N_("Maria - 30 years of joy"), N_("With love, your friends"), N_("") } },
};

/* Progress of the credits (0..1) while a video is previewed or exported;
 * negative while editing, which shows the whole block still. */
static gdouble tpl_progress = -1;

static gdouble tpl_time = -1, tpl_total = 0;

void
img_template_set_progress( gdouble p )
{
	tpl_progress = p;
	tpl_time = -1;
}

/* Seconds since the still part started and its length; enables the
 * entrance/exit animation of the template text */
void
img_template_set_time( gdouble t, gdouble total )
{
	tpl_time = t;
	tpl_total = total;
}
#define N_TEMPLATES ( (gint)G_N_ELEMENTS( templates ) )

gint
img_template_count( void )
{
	return( N_TEMPLATES );
}

const gchar *
img_template_name( gint id )
{
	return( id >= 1 && id <= N_TEMPLATES ? _( templates[id - 1].name ) : _("None") );
}

static gboolean
empty( const gchar *s )
{
	return( s == NULL || *s == 0 );
}

void
img_template_apply_defaults( slide_struct *slide )
{
	const ImgTemplate *t;
	gchar            **field[4];
	gint               i;

	if( slide->tpl_id < 1 || slide->tpl_id > N_TEMPLATES )
		return;
	t = &templates[slide->tpl_id - 1];

	field[0] = &slide->tpl_headline;
	field[1] = &slide->tpl_caption;
	field[2] = &slide->tpl_brand;
	field[3] = &slide->tpl_credit;

	/* A new template on a slide without any text gets example texts */
	if( empty( *field[0] ) && empty( *field[1] ) && empty( *field[2] ) && empty( *field[3] ) )
		for( i = 0; i < 4; i++ )
		{
			g_free( *field[i] );
			*field[i] = g_strdup( t->sample[i] && *t->sample[i] ? _( t->sample[i] ) : "" );
		}

	img_brand_apply_to_slide( slide );
	if( slide->fx_kind == 0 && slide->tpl_id >= 17 )
	{
		/* a festive template brings its own effect, which can be changed in Effects */
		slide->fx_kind = slide->tpl_id == 17 ? 1 : slide->tpl_id == 18 ? 4 : 3;
		slide->fx_amount = 50;
	}
	if( ! slide->tpl_color_set )
	{
		memcpy( slide->tpl_color, t->color, sizeof( t->color ) );
		slide->tpl_color_set = TRUE;
	}
}

/* ---- drawing helpers ---------------------------------------------------- */

/* Per-slide style, set at the start of every render */
static const gchar *r_font = NULL;
static gdouble      r_scale = 1.0, r_dx = 0, r_dy = 0, r_u = 10;
static gdouble      r_txt[3];
static gboolean     r_txt_set = FALSE;
static gint         r_effect = 0;

static PangoLayout *
make_layout( cairo_t *cr, const gchar *text, const gchar *fonts, gdouble px,
			 gdouble width, PangoAlignment align, gboolean upper, gboolean bold )
{
	PangoLayout          *layout = pango_cairo_create_layout( cr );
	PangoFontDescription *fd;
	gchar                *t = upper ? g_utf8_strup( text, -1 ) : g_strdup( text );

	if( r_font )
	{
		gchar *f = g_strconcat( r_font, ",Sans", NULL );
		fd = pango_font_description_from_string( f );
		g_free( f );
	}
	else
		fd = pango_font_description_from_string( fonts );
	pango_font_description_set_absolute_size( fd, px * r_scale * PANGO_SCALE );
	if( bold )
		pango_font_description_set_weight( fd, PANGO_WEIGHT_BOLD );
	pango_layout_set_font_description( layout, fd );
	pango_layout_set_width( layout, (gint)( width * PANGO_SCALE ) );
	pango_layout_set_wrap( layout, PANGO_WRAP_WORD_CHAR );
	pango_layout_set_alignment( layout, align );
	pango_layout_set_text( layout, t, -1 );
	pango_font_description_free( fd );
	g_free( t );
	return( layout );
}

/* Shrinks the layout to the real width of its text (up to @max) and returns the size */
static void
fit_width( PangoLayout *l, gdouble max, gint *w, gint *h )
{
	pango_layout_set_width( l, -1 );
	pango_layout_get_pixel_size( l, w, h );
	if( *w > max )
	{
		pango_layout_set_width( l, (gint)( max * PANGO_SCALE ) );
		pango_layout_get_pixel_size( l, w, h );
	}
}

static gdouble
layout_height( PangoLayout *l )
{
	gint w, h;
	pango_layout_get_pixel_size( l, &w, &h );
	return( h );
}

/* Where the texts of the last template drawn are (for dragging them) */
static gdouble bb_x0, bb_y0, bb_x1, bb_y1;
static gboolean bb_any = FALSE;

static void
bb_add( cairo_t *cr, PangoLayout *l, gdouble x, gdouble y )
{
	PangoRectangle ink;
	gdouble x0, y0, x1, y1;

	pango_layout_get_pixel_extents( l, &ink, NULL );
	if( ink.width <= 0 || ink.height <= 0 )
		return;
	/* the editing view draws the templates with no transformation, so the
	 * coordinates are those of the frame */
	(void)cr;
	x0 = x + ink.x; y0 = y + ink.y; x1 = x0 + ink.width; y1 = y0 + ink.height;
	if( ! bb_any )
	{
		bb_x0 = MIN( x0, x1 ); bb_y0 = MIN( y0, y1 ); bb_x1 = MAX( x0, x1 ); bb_y1 = MAX( y0, y1 );
		bb_any = TRUE;
	}
	else
	{
		bb_x0 = MIN( bb_x0, MIN( x0, x1 ) ); bb_y0 = MIN( bb_y0, MIN( y0, y1 ) );
		bb_x1 = MAX( bb_x1, MAX( x0, x1 ) ); bb_y1 = MAX( bb_y1, MAX( y0, y1 ) );
	}
}

static void
show_layout( cairo_t *cr, PangoLayout *l, gdouble x, gdouble y,
			 gdouble r, gdouble g, gdouble b, gdouble a, gboolean shadow )
{
	x += r_dx;
	y += r_dy;
	bb_add( cr, l, x, y );
	if( r_txt_set &&
		( ( r >= 0.99 && g >= 0.99 && b >= 0.99 ) || ( r == 0.15 && g == 0.15 ) ) )
	{
		r = r_txt[0]; g = r_txt[1]; b = r_txt[2];
	}
	switch( r_effect )
	{
	case 1: shadow = FALSE; break;
	case 2: shadow = TRUE;  break;
	case 3:                                   /* outline */
		shadow = FALSE;
		cairo_save( cr );
		cairo_move_to( cr, x, y );
		pango_cairo_layout_path( cr, l );
		cairo_set_line_join( cr, CAIRO_LINE_JOIN_ROUND );
		cairo_set_line_width( cr, MAX( 2.0, r_u * 0.012 ) );
		cairo_set_source_rgba( cr, 0, 0, 0, a );
		cairo_stroke( cr );
		cairo_restore( cr );
		break;
	case 4:                                   /* glow: soft halo in the text colour */
	{
		gint i, k;
		shadow = FALSE;
		for( k = 1; k <= 3; k++ )
			for( i = 0; i < 12; i++ )
			{
				gdouble ang = i * G_PI / 6, rad = r_u * 0.006 * k;
				cairo_set_source_rgba( cr, r, g, b, 0.10 * a );
				cairo_move_to( cr, x + cos( ang ) * rad, y + sin( ang ) * rad );
				pango_cairo_show_layout( cr, l );
			}
		break;
	}
	default: break;
	}
	if( shadow )
	{
		cairo_set_source_rgba( cr, 0, 0, 0, 0.55 * a );
		cairo_move_to( cr, x + 2, y + 2 );
		pango_cairo_show_layout( cr, l );
	}
	cairo_set_source_rgba( cr, r, g, b, a );
	cairo_move_to( cr, x, y );
	pango_cairo_show_layout( cr, l );
}

/* Dark gradient from transparent (at y0) to @amax at the bottom */
static void
bottom_scrim( cairo_t *cr, gdouble w, gdouble h, gdouble y0, gdouble amax )
{
	cairo_pattern_t *p = cairo_pattern_create_linear( 0, y0, 0, h );

	cairo_pattern_add_color_stop_rgba( p, 0.0, 0, 0, 0, 0 );
	cairo_pattern_add_color_stop_rgba( p, 0.45, 0, 0, 0, amax * 0.55 );
	cairo_pattern_add_color_stop_rgba( p, 1.0, 0, 0, 0, amax );
	cairo_set_source( cr, p );
	cairo_rectangle( cr, 0, y0, w, h - y0 );
	cairo_fill( cr );
	cairo_pattern_destroy( p );
}

static void
overlay( cairo_t *cr, gdouble w, gdouble h, gdouble r, gdouble g, gdouble b, gdouble a )
{
	cairo_set_source_rgba( cr, r, g, b, a );
	cairo_rectangle( cr, 0, 0, w, h );
	cairo_fill( cr );
}

/* ---- the templates ------------------------------------------------------ */

static void render_credits( cairo_t *cr, gdouble W, gdouble H, const slide_struct *s );

static void template_draw( cairo_t *cr, gint iw, gint ih, const slide_struct *s );

#define ANIM_DELAY 0.15
#define ANIM_IN  0.9
#define ANIM_OUT 0.4

void
img_template_render( cairo_t *cr, gint iw, gint ih, const slide_struct *s )
{
	gdouble a_in = 1, a_out = 1, e, alpha, ox = 0, oy = 0, sc = 1;
	gdouble t = tpl_time, tot = tpl_total;

	/* Own time window: appears after tpl_t0 and stays for tpl_dur */
	if( s && t >= 0 && ( s->tpl_t0 > 0 || s->tpl_dur > 0 ) )
	{
		gdouble end = s->tpl_dur > 0 ? MIN( tot, s->tpl_t0 + s->tpl_dur ) : tot;

		if( t < s->tpl_t0 || t > end )
			return;
		t -= s->tpl_t0;
		tot = end - s->tpl_t0;
	}
	if( ! s || s->tpl_anim == 4 || tpl_time < 0 )
	{
		template_draw( cr, iw, ih, s );
		return;
	}
	a_in = CLAMP( ( t - ANIM_DELAY ) / ANIM_IN, 0, 1 );
	a_out = CLAMP( ( tot - t ) / ANIM_OUT, 0, 1 );
	a_in = 1 - pow( 1 - a_in, 3 );
	e = MIN( a_in, a_out );
	alpha = e;
	if( s->tpl_anim == 0 )
		oy = ( 1 - e ) * ih * 0.025 * ( a_in < a_out ? 1 : -1 );
	else if( s->tpl_anim == 2 )
		oy = ( 1 - e ) * ih * 0.05 * ( a_in < a_out ? 1 : -1 );
	else if( s->tpl_anim == 3 )
		sc = 0.88 + 0.12 * e;
	if( alpha <= 0.002 )
		return;
	cairo_save( cr );
	cairo_translate( cr, ox + iw * ( 1 - sc ) / 2, oy + ih * ( 1 - sc ) / 2 );
	cairo_scale( cr, sc, sc );
	cairo_push_group( cr );
	template_draw( cr, iw, ih, s );
	cairo_pop_group_to_source( cr );
	cairo_paint_with_alpha( cr, alpha );
	cairo_restore( cr );
}


/* ---- decorations for the festive templates ------------------------------ */

static void
ornament_ball( cairo_t *cr, gdouble x, gdouble y, gdouble r, gdouble cr_, gdouble cg, gdouble cb, gdouble line_from )
{
	cairo_pattern_t *p;

	cairo_set_source_rgba( cr, 1, 1, 1, 0.55 );
	cairo_set_line_width( cr, MAX( 1.0, r * 0.07 ) );
	cairo_move_to( cr, x, line_from );
	cairo_line_to( cr, x, y - r );
	cairo_stroke( cr );
	cairo_set_source_rgb( cr, 0.85, 0.7, 0.25 );
	cairo_rectangle( cr, x - r * 0.22, y - r * 1.12, r * 0.44, r * 0.2 );
	cairo_fill( cr );
	p = cairo_pattern_create_radial( x - r * 0.35, y - r * 0.4, r * 0.08, x, y, r * 1.05 );
	cairo_pattern_add_color_stop_rgb( p, 0, MIN( 1, cr_ + 0.5 ), MIN( 1, cg + 0.5 ), MIN( 1, cb + 0.5 ) );
	cairo_pattern_add_color_stop_rgb( p, 0.5, cr_, cg, cb );
	cairo_pattern_add_color_stop_rgb( p, 1, cr_ * 0.45, cg * 0.45, cb * 0.45 );
	cairo_set_source( cr, p );
	cairo_arc( cr, x, y, r, 0, 2 * G_PI );
	cairo_fill( cr );
	cairo_pattern_destroy( p );
}

static void
holly_sprig( cairo_t *cr, gdouble x, gdouble y, gdouble size, gdouble flip )
{
	gint i;

	cairo_save( cr );
	cairo_translate( cr, x, y );
	cairo_scale( cr, flip, 1 );
	for( i = 0; i < 2; i++ )
	{
		cairo_save( cr );
		cairo_rotate( cr, ( i ? -0.55 : -1.35 ) );
		cairo_move_to( cr, 0, 0 );
		cairo_curve_to( cr, size * 0.35, -size * 0.28, size * 0.75, -size * 0.2, size, 0 );
		cairo_curve_to( cr, size * 0.75, size * 0.2, size * 0.35, size * 0.28, 0, 0 );
		cairo_close_path( cr );
		cairo_set_source_rgb( cr, 0.10, 0.45, 0.20 );
		cairo_fill_preserve( cr );
		cairo_set_source_rgba( cr, 0, 0.2, 0.05, 0.8 );
		cairo_set_line_width( cr, MAX( 1.0, size * 0.025 ) );
		cairo_stroke( cr );
		cairo_move_to( cr, 0, 0 );
		cairo_line_to( cr, size * 0.9, 0 );
		cairo_set_source_rgba( cr, 0.6, 0.9, 0.6, 0.5 );
		cairo_stroke( cr );
		cairo_restore( cr );
	}
	for( i = 0; i < 3; i++ )
	{
		gdouble bx = ( i - 1 ) * size * 0.14, by = ( i == 1 ? -size * 0.06 : size * 0.04 ), br = size * 0.115;
		cairo_pattern_t *p = cairo_pattern_create_radial( bx - br * 0.3, by - br * 0.3, br * 0.1, bx, by, br );

		cairo_pattern_add_color_stop_rgb( p, 0, 1.0, 0.55, 0.5 );
		cairo_pattern_add_color_stop_rgb( p, 0.5, 0.85, 0.08, 0.12 );
		cairo_pattern_add_color_stop_rgb( p, 1, 0.5, 0.02, 0.06 );
		cairo_set_source( cr, p );
		cairo_arc( cr, bx, by, br, 0, 2 * G_PI );
		cairo_fill( cr );
		cairo_pattern_destroy( p );
	}
	cairo_restore( cr );
}

static void
star_shape( cairo_t *cr, gdouble x, gdouble y, gdouble r, gdouble a, gdouble cr_, gdouble cg, gdouble cb )
{
	gdouble w = r * 0.16;

	cairo_set_source_rgba( cr, cr_, cg, cb, a );
	cairo_move_to( cr, x, y - r );
	cairo_line_to( cr, x + w, y - w ); cairo_line_to( cr, x + r, y );
	cairo_line_to( cr, x + w, y + w ); cairo_line_to( cr, x, y + r );
	cairo_line_to( cr, x - w, y + w ); cairo_line_to( cr, x - r, y );
	cairo_line_to( cr, x - w, y - w );
	cairo_close_path( cr );
	cairo_fill( cr );
}

static void
party_balloon( cairo_t *cr, gdouble x, gdouble y, gdouble r, gdouble cr_, gdouble cg, gdouble cb )
{
	cairo_pattern_t *p;

	cairo_set_source_rgba( cr, 1, 1, 1, 0.6 );
	cairo_set_line_width( cr, MAX( 1.0, r * 0.05 ) );
	cairo_move_to( cr, x, y + r * 1.2 );
	cairo_curve_to( cr, x - r * 0.4, y + r * 2.0, x + r * 0.4, y + r * 2.8, x, y + r * 3.6 );
	cairo_stroke( cr );
	cairo_set_source_rgb( cr, cr_ * 0.8, cg * 0.8, cb * 0.8 );
	cairo_move_to( cr, x, y + r * 1.12 );
	cairo_line_to( cr, x - r * 0.12, y + r * 1.32 );
	cairo_line_to( cr, x + r * 0.12, y + r * 1.32 );
	cairo_close_path( cr );
	cairo_fill( cr );
	cairo_save( cr );
	cairo_translate( cr, x, y );
	cairo_scale( cr, 0.82, 1 );
	p = cairo_pattern_create_radial( -r * 0.35, -r * 0.4, r * 0.1, 0, 0, r * 1.2 );
	cairo_pattern_add_color_stop_rgb( p, 0, MIN( 1, cr_ + 0.45 ), MIN( 1, cg + 0.45 ), MIN( 1, cb + 0.45 ) );
	cairo_pattern_add_color_stop_rgb( p, 0.55, cr_, cg, cb );
	cairo_pattern_add_color_stop_rgb( p, 1, cr_ * 0.55, cg * 0.55, cb * 0.55 );
	cairo_set_source( cr, p );
	cairo_arc( cr, 0, 0, r, 0, 2 * G_PI );
	cairo_fill( cr );
	cairo_pattern_destroy( p );
	cairo_restore( cr );
}

static void
vignette( cairo_t *cr, gdouble W, gdouble H, gdouble r, gdouble g, gdouble b, gdouble a )
{
	cairo_pattern_t *p = cairo_pattern_create_radial( W / 2, H / 2, MIN( W, H ) * 0.25, W / 2, H / 2, MAX( W, H ) * 0.75 );

	cairo_pattern_add_color_stop_rgba( p, 0, r, g, b, a * 0.35 );
	cairo_pattern_add_color_stop_rgba( p, 1, r * 0.4, g * 0.4, b * 0.4, a );
	cairo_set_source( cr, p );
	cairo_rectangle( cr, 0, 0, W, H );
	cairo_fill( cr );
	cairo_pattern_destroy( p );
}

static void
template_draw( cairo_t *cr, gint iw, gint ih, const slide_struct *s )
{
	gdouble      W = iw, H = ih;
	gdouble      u = MIN( W, H * 0.62 );    /* size unit, works for any shape */
	gdouble      mx = W * 0.06, tw = W * 0.88;
	const gdouble *c = s->tpl_color;
	PangoLayout *lh = NULL, *lc = NULL, *lb = NULL, *lk = NULL;
	gdouble      hh = 0, hc = 0, hb = 0, hk = 0, y;
	gboolean     has_h, has_c, has_b, has_k;

	bb_any = FALSE;
	if( s->tpl_id < 1 || s->tpl_id > N_TEMPLATES || iw < 8 || ih < 8 )
		return;

	r_font    = ( s->tpl_font && *s->tpl_font ) ? s->tpl_font : NULL;
	r_scale   = s->tpl_scale > 0 ? s->tpl_scale : 1.0;
	r_dx      = s->tpl_dx * W;
	r_dy      = s->tpl_dy * H;
	r_u       = u;
	r_txt_set = s->tpl_txt_set;
	memcpy( r_txt, s->tpl_txt, sizeof( r_txt ) );
	r_effect  = s->tpl_effect;

	has_h = ! empty( s->tpl_headline );
	has_c = ! empty( s->tpl_caption );
	has_b = ! empty( s->tpl_brand );
	has_k = ! empty( s->tpl_credit );

	cairo_save( cr );

	switch( s->tpl_id )
	{
	case 1: /* News post: dark gradient, yellow headline, white caption */
		bottom_scrim( cr, W, H, H * 0.38, 0.92 );
		if( has_k ) { lk = make_layout( cr, s->tpl_credit, FONT_SMALL, u * 0.024, W * 0.8, PANGO_ALIGN_LEFT, FALSE, FALSE );
					  hk = layout_height( lk ); }
		if( has_b ) { lb = make_layout( cr, s->tpl_brand, FONT_CAPTION, u * 0.036, tw, PANGO_ALIGN_CENTER, TRUE, TRUE );
					  hb = layout_height( lb ); }
		if( has_c ) { lc = make_layout( cr, s->tpl_caption, FONT_CAPTION, u * 0.066, tw, PANGO_ALIGN_CENTER, TRUE, TRUE );
					  hc = layout_height( lc ); }
		if( has_h ) { lh = make_layout( cr, s->tpl_headline, FONT_HEAD, u * 0.125, tw, PANGO_ALIGN_CENTER, TRUE, FALSE );
					  hh = layout_height( lh ); }
		if( lk ) show_layout( cr, lk, W * 0.08, H - H * 0.022 - hk, 1, 1, 1, 0.6, FALSE );
		y = H - H * 0.085;
		if( lb ) { y -= hb; show_layout( cr, lb, mx, y, 1, 1, 1, 1, FALSE ); y -= H * 0.012; }
		if( lc ) { y -= hc; show_layout( cr, lc, mx, y, 1, 1, 1, 1, FALSE ); y -= H * 0.014; }
		if( lh ) { y -= hh; show_layout( cr, lh, mx, y, c[0], c[1], c[2], 1, FALSE ); }
		break;

	case 2: /* Centered statement */
		overlay( cr, W, H, 0, 0, 0, 0.55 );
		if( has_h ) { lh = make_layout( cr, s->tpl_headline, FONT_HEAD, u * 0.15, tw, PANGO_ALIGN_CENTER, TRUE, FALSE );
					  hh = layout_height( lh ); }
		if( has_c ) { lc = make_layout( cr, s->tpl_caption, FONT_CAPTION, u * 0.06, tw, PANGO_ALIGN_CENTER, FALSE, TRUE );
					  hc = layout_height( lc ); }
		y = ( H - ( hh + hc + ( lh && lc ? H * 0.02 : 0 ) ) ) / 2;
		if( lh ) { show_layout( cr, lh, mx, y, c[0], c[1], c[2], 1, TRUE ); y += hh + H * 0.02; }
		if( lc ) show_layout( cr, lc, mx, y, 1, 1, 1, 1, TRUE );
		if( has_b ) { lb = make_layout( cr, s->tpl_brand, FONT_CAPTION, u * 0.034, tw, PANGO_ALIGN_CENTER, TRUE, TRUE );
					  show_layout( cr, lb, mx, H - H * 0.075 - layout_height( lb ), 1, 1, 1, 0.95, TRUE ); }
		if( has_k ) { lk = make_layout( cr, s->tpl_credit, FONT_SMALL, u * 0.024, W * 0.8, PANGO_ALIGN_LEFT, FALSE, FALSE );
					  show_layout( cr, lk, W * 0.06, H - H * 0.022 - layout_height( lk ), 1, 1, 1, 0.65, TRUE ); }
		break;

	case 3: /* Quote */
		overlay( cr, W, H, 0, 0, 0, 0.62 );
		{
			PangoLayout *lq = make_layout( cr, "\xe2\x80\x9c", FONT_SERIF, u * 0.34, tw, PANGO_ALIGN_CENTER, FALSE, TRUE );
			gdouble hq = layout_height( lq ) * 0.55;   /* the glyph has lots of empty space */
			gdouble total, ha = 0;
			gchar  *author = has_h ? g_strdup_printf( "\xe2\x80\x94 %s", s->tpl_headline ) : NULL;

			if( has_c ) { lc = make_layout( cr, s->tpl_caption, FONT_SERIF, u * 0.062, W * 0.8, PANGO_ALIGN_CENTER, FALSE, FALSE );
						  hc = layout_height( lc ); }
			if( author ) { lh = make_layout( cr, author, FONT_CAPTION, u * 0.042, W * 0.8, PANGO_ALIGN_CENTER, FALSE, TRUE );
						   ha = layout_height( lh ); }
			total = hq + hc + ha + H * 0.03;
			y = ( H - total ) / 2;
			show_layout( cr, lq, mx, y - layout_height( lq ) * 0.30, c[0], c[1], c[2], 1, FALSE );
			y += hq;
			if( lc ) { show_layout( cr, lc, W * 0.10, y, 1, 1, 1, 1, TRUE ); y += hc + H * 0.03; }
			if( lh ) show_layout( cr, lh, W * 0.10, y, c[0], c[1], c[2], 1, TRUE );
			g_object_unref( lq );
			g_free( author );
		}
		if( has_b ) { lb = make_layout( cr, s->tpl_brand, FONT_CAPTION, u * 0.034, tw, PANGO_ALIGN_CENTER, TRUE, TRUE );
					  show_layout( cr, lb, mx, H - H * 0.075 - layout_height( lb ), 1, 1, 1, 0.95, TRUE ); }
		if( has_k ) { lk = make_layout( cr, s->tpl_credit, FONT_SMALL, u * 0.024, W * 0.8, PANGO_ALIGN_LEFT, FALSE, FALSE );
					  show_layout( cr, lk, W * 0.06, H - H * 0.022 - layout_height( lk ), 1, 1, 1, 0.65, TRUE ); }
		break;

	case 4: /* Lower third: coloured bar with title and subtitle */
	{
		gdouble pad = u * 0.035, bar_h, bar_y, bw = W * 0.86;

		if( has_h ) { lh = make_layout( cr, s->tpl_headline, FONT_CAPTION, u * 0.062, bw, PANGO_ALIGN_LEFT, FALSE, TRUE );
					  hh = layout_height( lh ); }
		if( has_c ) { lc = make_layout( cr, s->tpl_caption, FONT_SMALL, u * 0.04, bw, PANGO_ALIGN_LEFT, FALSE, FALSE );
					  hc = layout_height( lc ); }
		bar_h = pad * 2 + hh + hc + ( lh && lc ? pad * 0.3 : 0 );
		bar_y = H - H * 0.10 - bar_h;
		if( lh || lc )
		{
			cairo_set_source_rgba( cr, c[0], c[1], c[2], 0.93 );
			cairo_rectangle( cr, 0, bar_y + r_dy, W, bar_h );
			cairo_fill( cr );
			cairo_set_source_rgba( cr, 1, 1, 1, 0.9 );          /* thin accent line */
			cairo_rectangle( cr, 0, bar_y + r_dy, W * 0.06 - pad * 0.3, bar_h );
			cairo_fill( cr );
		}
		y = bar_y + pad;
		if( lh ) { show_layout( cr, lh, W * 0.07, y, 1, 1, 1, 1, FALSE ); y += hh + pad * 0.3; }
		if( lc ) show_layout( cr, lc, W * 0.07, y, 1, 1, 1, 0.95, FALSE );
		if( has_b ) { lb = make_layout( cr, s->tpl_brand, FONT_CAPTION, u * 0.032, bw, PANGO_ALIGN_LEFT, TRUE, TRUE );
					  show_layout( cr, lb, W * 0.07, bar_y - layout_height( lb ) - H * 0.008, 1, 1, 1, 1, TRUE ); }
		if( has_k ) { lk = make_layout( cr, s->tpl_credit, FONT_SMALL, u * 0.024, W * 0.8, PANGO_ALIGN_LEFT, FALSE, FALSE );
					  show_layout( cr, lk, W * 0.07, H - H * 0.03 - layout_height( lk ), 1, 1, 1, 0.8, TRUE ); }
		break;
	}

	case 5: /* Title card: colour overlay, centred title */
		overlay( cr, W, H, c[0], c[1], c[2], 0.82 );
		if( has_h ) { lh = make_layout( cr, s->tpl_headline, FONT_HEAD, u * 0.115, tw, PANGO_ALIGN_CENTER, FALSE, FALSE );
					  hh = layout_height( lh ); }
		if( has_c ) { lc = make_layout( cr, s->tpl_caption, FONT_CAPTION, u * 0.052, tw, PANGO_ALIGN_CENTER, FALSE, TRUE );
					  hc = layout_height( lc ); }
		y = ( H - ( hh + hc + ( lh && lc ? H * 0.03 : 0 ) ) ) / 2;
		if( lh ) { show_layout( cr, lh, mx, y, 1, 1, 1, 1, FALSE ); y += hh + H * 0.03; }
		if( lc ) show_layout( cr, lc, mx, y, 1, 1, 1, 0.92, FALSE );
		/* thin rule between title and author */
		cairo_set_source_rgba( cr, 1, 1, 1, 0.55 );
		cairo_rectangle( cr, W * 0.4 + r_dx, H - H * 0.125 + r_dy, W * 0.2, 2 );
		cairo_fill( cr );
		if( has_b ) { lb = make_layout( cr, s->tpl_brand, FONT_CAPTION, u * 0.038, tw, PANGO_ALIGN_CENTER, FALSE, TRUE );
					  show_layout( cr, lb, mx, H - H * 0.10, 1, 1, 1, 0.95, FALSE ); }
		if( has_k ) { lk = make_layout( cr, s->tpl_credit, FONT_SMALL, u * 0.024, W * 0.8, PANGO_ALIGN_LEFT, FALSE, FALSE );
					  show_layout( cr, lk, W * 0.06, H - H * 0.022 - layout_height( lk ), 1, 1, 1, 0.75, FALSE ); }
		break;

	case 6: /* Date and place: big accent date, bottom left */
		bottom_scrim( cr, W, H, H * 0.45, 0.8 );
		if( has_k ) { lk = make_layout( cr, s->tpl_credit, FONT_SMALL, u * 0.026, W * 0.8, PANGO_ALIGN_LEFT, FALSE, FALSE );
					  hk = layout_height( lk ); }
		if( has_c ) { lc = make_layout( cr, s->tpl_caption, FONT_CAPTION, u * 0.05, W * 0.86, PANGO_ALIGN_LEFT, FALSE, TRUE );
					  hc = layout_height( lc ); }
		if( has_h ) { lh = make_layout( cr, s->tpl_headline, FONT_HEAD, u * 0.105, W * 0.86, PANGO_ALIGN_LEFT, TRUE, FALSE );
					  hh = layout_height( lh ); }
		y = H - H * 0.075;
		if( lk ) { y -= hk; show_layout( cr, lk, W * 0.07, y, 1, 1, 1, 0.75, TRUE ); y -= H * 0.01; }
		if( lc ) { y -= hc; show_layout( cr, lc, W * 0.07, y, 1, 1, 1, 1, TRUE ); y -= H * 0.008; }
		if( lh ) { y -= hh; show_layout( cr, lh, W * 0.07, y, c[0], c[1], c[2], 1, TRUE ); }
		if( has_b ) { lb = make_layout( cr, s->tpl_brand, FONT_CAPTION, u * 0.03, W * 0.4, PANGO_ALIGN_RIGHT, TRUE, TRUE );
					  show_layout( cr, lb, W * 0.93 - W * 0.4, H * 0.035, 1, 1, 1, 0.9, TRUE ); }
		break;

	case 9: /* Elegant title: serif, thin double frame, ornament */
	{
		gdouble m = u * 0.05, lw0 = MAX( 1.5, u * 0.004 );
		gdouble tw2 = W * 0.76;
		overlay( cr, W, H, 0, 0, 0, 0.42 );
		cairo_set_source_rgba( cr, c[0], c[1], c[2], 0.9 );
		cairo_set_line_width( cr, lw0 );
		cairo_rectangle( cr, m, m, W - 2 * m, H - 2 * m );
		cairo_stroke( cr );
		cairo_rectangle( cr, m * 1.5, m * 1.5, W - 3 * m, H - 3 * m );
		cairo_set_source_rgba( cr, 1, 1, 1, 0.5 );
		cairo_stroke( cr );
		if( has_h ) { lh = make_layout( cr, s->tpl_headline, FONT_SERIF, u * 0.11, tw2, PANGO_ALIGN_CENTER, FALSE, FALSE );
					  hh = layout_height( lh ); }
		if( has_c ) { lc = make_layout( cr, s->tpl_caption, FONT_SERIF, u * 0.05, tw2, PANGO_ALIGN_CENTER, FALSE, FALSE );
					  hc = layout_height( lc ); }
		{
			gdouble orn = ( lh && lc ) ? u * 0.07 : 0;
			y = ( H - ( hh + hc + orn ) ) / 2;
			if( lh ) { show_layout( cr, lh, W * 0.12, y, 1, 1, 1, 1, TRUE ); y += hh; }
			if( orn )
			{
				gdouble cx = W / 2 + r_dx, cy = y + orn / 2 + r_dy, d = u * 0.012;
				cairo_set_source_rgba( cr, c[0], c[1], c[2], 1 );
				cairo_rectangle( cr, cx - u * 0.12, cy - lw0 / 2, u * 0.095, lw0 );
				cairo_rectangle( cr, cx + u * 0.025, cy - lw0 / 2, u * 0.095, lw0 );
				cairo_fill( cr );
				cairo_move_to( cr, cx, cy - d ); cairo_line_to( cr, cx + d, cy );
				cairo_line_to( cr, cx, cy + d ); cairo_line_to( cr, cx - d, cy );
				cairo_close_path( cr );
				cairo_fill( cr );
				y += orn;
			}
			if( lc ) show_layout( cr, lc, W * 0.12, y, 1, 1, 1, 0.92, TRUE );
		}
		if( has_b ) { lb = make_layout( cr, s->tpl_brand, FONT_SMALL, u * 0.03, tw, PANGO_ALIGN_CENTER, TRUE, FALSE );
					  show_layout( cr, lb, mx, H - m * 2.6 - layout_height( lb ), c[0], c[1], c[2], 1, TRUE ); }
		if( has_k ) { lk = make_layout( cr, s->tpl_credit, FONT_SMALL, u * 0.024, W * 0.8, PANGO_ALIGN_LEFT, FALSE, FALSE );
					  show_layout( cr, lk, m * 2, H - m * 1.8 - layout_height( lk ), 1, 1, 1, 0.7, FALSE ); }
		break;
	}

	case 10: /* Colour block: panel on the left (landscape) or at the bottom (portrait) */
	{
		gdouble px, py, pw, ph, pad;
		if( W >= H ) { px = 0; py = 0; pw = W * 0.5; ph = H; }
		else         { px = 0; py = H * 0.5; pw = W; ph = H * 0.5; }
		pad = u * 0.06;
		cairo_set_source_rgba( cr, c[0], c[1], c[2], 0.94 );
		cairo_rectangle( cr, px, py, pw, ph );
		cairo_fill( cr );
		cairo_set_source_rgba( cr, 1, 1, 1, 0.9 );
		cairo_rectangle( cr, px + pad + r_dx, py + pad * 0.9 + r_dy, u * 0.12, MAX( 3.0, u * 0.01 ) );
		cairo_fill( cr );
		if( has_b ) { lb = make_layout( cr, s->tpl_brand, FONT_CAPTION, u * 0.03, pw - 2 * pad, PANGO_ALIGN_LEFT, TRUE, TRUE );
					  hb = layout_height( lb ); }
		if( has_h ) { lh = make_layout( cr, s->tpl_headline, FONT_HEAD, u * 0.115, pw - 2 * pad, PANGO_ALIGN_LEFT, TRUE, FALSE );
					  hh = layout_height( lh ); }
		if( has_c ) { lc = make_layout( cr, s->tpl_caption, FONT_SMALL, u * 0.04, pw - 2 * pad, PANGO_ALIGN_LEFT, FALSE, FALSE );
					  hc = layout_height( lc ); }
		y = py + ( ph - ( hh + hc + ( lh && lc ? pad * 0.6 : 0 ) ) ) / 2;
		if( lh ) { show_layout( cr, lh, px + pad, y, 1, 1, 1, 1, FALSE ); y += hh + pad * 0.6; }
		if( lc ) show_layout( cr, lc, px + pad, y, 1, 1, 1, 0.95, FALSE );
		if( lb ) show_layout( cr, lb, px + pad, py + ph - pad * 0.8 - hb, 1, 1, 1, 0.9, FALSE );
		if( has_k ) { lk = make_layout( cr, s->tpl_credit, FONT_SMALL, u * 0.022, W * 0.8, PANGO_ALIGN_LEFT, FALSE, FALSE );
					  show_layout( cr, lk, W * 0.97 - W * 0.4, H - H * 0.02 - layout_height( lk ), 1, 1, 1, 0.7, TRUE ); }
		break;
	}

	case 11: /* Minimal: title in the top left corner over a soft shade */
	{
		cairo_pattern_t *p = cairo_pattern_create_linear( 0, 0, 0, H * 0.34 );
		gdouble pad = u * 0.06;
		cairo_pattern_add_color_stop_rgba( p, 0, 0, 0, 0, 0.72 );
		cairo_pattern_add_color_stop_rgba( p, 1, 0, 0, 0, 0 );
		cairo_set_source( cr, p );
		cairo_rectangle( cr, 0, 0, W, H * 0.34 );
		cairo_fill( cr );
		cairo_pattern_destroy( p );
		if( has_h ) { lh = make_layout( cr, s->tpl_headline, FONT_CAPTION, u * 0.062, W * 0.7, PANGO_ALIGN_LEFT, FALSE, TRUE );
					  hh = layout_height( lh ); }
		if( has_c ) { lc = make_layout( cr, s->tpl_caption, FONT_SMALL, u * 0.036, W * 0.7, PANGO_ALIGN_LEFT, FALSE, FALSE );
					  hc = layout_height( lc ); }
		y = pad;
		if( lh ) { show_layout( cr, lh, pad, y, 1, 1, 1, 1, TRUE ); y += hh + u * 0.012; }
		cairo_set_source_rgba( cr, c[0], c[1], c[2], 1 );
		cairo_rectangle( cr, pad + r_dx, y + r_dy, u * 0.13, MAX( 3.0, u * 0.01 ) );
		cairo_fill( cr );
		y += u * 0.03;
		if( lc ) show_layout( cr, lc, pad, y, 1, 1, 1, 0.92, TRUE );
		if( has_b ) { lb = make_layout( cr, s->tpl_brand, FONT_CAPTION, u * 0.03, W * 0.4, PANGO_ALIGN_RIGHT, TRUE, TRUE );
					  show_layout( cr, lb, W - pad - W * 0.4, H - pad * 0.7 - layout_height( lb ), 1, 1, 1, 0.9, TRUE ); }
		if( has_k ) { lk = make_layout( cr, s->tpl_credit, FONT_SMALL, u * 0.022, W * 0.5, PANGO_ALIGN_LEFT, FALSE, FALSE );
					  show_layout( cr, lk, pad, H - pad * 0.7 - layout_height( lk ), 1, 1, 1, 0.75, TRUE ); }
		break;
	}

	case 12: /* Cinema: black bars, wide spaced title */
	{
		gdouble bar = H * 0.12;
		PangoAttrList *al;
		overlay( cr, W, H, 0, 0, 0, 0.25 );
		cairo_set_source_rgb( cr, 0, 0, 0 );
		cairo_rectangle( cr, 0, 0, W, bar );
		cairo_rectangle( cr, 0, H - bar, W, bar );
		cairo_fill( cr );
		if( has_h ) { lh = make_layout( cr, s->tpl_headline, FONT_SMALL, u * 0.085, tw, PANGO_ALIGN_CENTER, TRUE, FALSE );
					  al = pango_attr_list_new();
					  pango_attr_list_insert( al, pango_attr_letter_spacing_new( (gint)( u * 0.022 * PANGO_SCALE ) ) );
					  pango_layout_set_attributes( lh, al );
					  pango_attr_list_unref( al );
					  hh = layout_height( lh ); }
		if( has_c ) { lc = make_layout( cr, s->tpl_caption, FONT_SMALL, u * 0.034, tw, PANGO_ALIGN_CENTER, TRUE, FALSE );
					  al = pango_attr_list_new();
					  pango_attr_list_insert( al, pango_attr_letter_spacing_new( (gint)( u * 0.012 * PANGO_SCALE ) ) );
					  pango_layout_set_attributes( lc, al );
					  pango_attr_list_unref( al );
					  hc = layout_height( lc ); }
		y = ( H - ( hh + hc + u * 0.06 ) ) / 2;
		if( lh ) { show_layout( cr, lh, mx, y, 1, 1, 1, 1, TRUE ); y += hh + u * 0.02; }
		cairo_set_source_rgba( cr, c[0], c[1], c[2], 1 );
		cairo_rectangle( cr, W / 2 - u * 0.08 + r_dx, y + r_dy, u * 0.16, MAX( 2.0, u * 0.006 ) );
		cairo_fill( cr );
		y += u * 0.04;
		if( lc ) show_layout( cr, lc, mx, y, 1, 1, 1, 0.9, TRUE );
		if( has_b ) { lb = make_layout( cr, s->tpl_brand, FONT_SMALL, u * 0.028, tw, PANGO_ALIGN_CENTER, TRUE, FALSE );
					  show_layout( cr, lb, mx, H - bar / 2 - layout_height( lb ) / 2, 1, 1, 1, 0.8, FALSE ); }
		if( has_k ) { lk = make_layout( cr, s->tpl_credit, FONT_SMALL, u * 0.022, tw, PANGO_ALIGN_CENTER, FALSE, FALSE );
					  show_layout( cr, lk, mx, bar / 2 - layout_height( lk ) / 2, 1, 1, 1, 0.75, FALSE ); }
		break;
	}

	case 13: /* Chapter number: big accent number + title */
	{
		gint nw, nh;
		bottom_scrim( cr, W, H, H * 0.30, 0.9 );
		if( has_h ) { lh = make_layout( cr, s->tpl_headline, FONT_HEAD, u * 0.36, tw * 0.6, PANGO_ALIGN_LEFT, FALSE, FALSE );
					  pango_layout_get_pixel_size( lh, &nw, &nh ); hh = nh; }
		else { nw = 0; nh = 0; }
		if( has_c ) { lc = make_layout( cr, s->tpl_caption, FONT_CAPTION, u * 0.07, tw - nw - u * 0.05, PANGO_ALIGN_LEFT, TRUE, TRUE );
					  hc = layout_height( lc ); }
		y = H - H * 0.07 - MAX( hh, hc );
		if( lh ) show_layout( cr, lh, mx, y + ( MAX( hh, hc ) - hh ) / 2, c[0], c[1], c[2], 1, FALSE );
		if( lc ) show_layout( cr, lc, mx + nw + u * 0.05, y + ( MAX( hh, hc ) - hc ) / 2, 1, 1, 1, 1, FALSE );
		if( has_b ) { lb = make_layout( cr, s->tpl_brand, FONT_CAPTION, u * 0.03, W * 0.5, PANGO_ALIGN_LEFT, TRUE, TRUE );
					  show_layout( cr, lb, mx, H * 0.04, 1, 1, 1, 0.9, TRUE ); }
		if( has_k ) { lk = make_layout( cr, s->tpl_credit, FONT_SMALL, u * 0.022, W * 0.8, PANGO_ALIGN_LEFT, FALSE, FALSE );
					  show_layout( cr, lk, mx, H - H * 0.03 - layout_height( lk ), 1, 1, 1, 0.65, FALSE ); }
		break;
	}

	case 14: /* Sticker: tilted label */
	{
		gint    tw1 = 0, th1 = 0;
		gdouble pad = u * 0.045, sy;
		bottom_scrim( cr, W, H, H * 0.55, 0.55 );
		cairo_save( cr );
		cairo_translate( cr, W / 2, H * 0.46 );
		cairo_rotate( cr, -0.07 );
		if( has_h ) { lh = make_layout( cr, s->tpl_headline, FONT_HEAD, u * 0.15, W * 0.8 - 2 * pad, PANGO_ALIGN_CENTER, TRUE, FALSE );
					  fit_width( lh, W * 0.8 - 2 * pad, &tw1, &th1 ); hh = th1; }
		if( lh )
		{
			gdouble rw = tw1 + 2 * pad, rh = th1 + pad * 1.2, rx = -rw / 2 + r_dx, ry = -rh / 2 + r_dy, r = u * 0.025;
			cairo_new_sub_path( cr );
			cairo_arc( cr, rx + rw - r + 5, ry + r + 7, r, -G_PI / 2, 0 );
			cairo_arc( cr, rx + rw - r + 5, ry + rh - r + 7, r, 0, G_PI / 2 );
			cairo_arc( cr, rx + r + 5, ry + rh - r + 7, r, G_PI / 2, G_PI );
			cairo_arc( cr, rx + r + 5, ry + r + 7, r, G_PI, 3 * G_PI / 2 );
			cairo_close_path( cr );
			cairo_set_source_rgba( cr, 0, 0, 0, 0.35 );
			cairo_fill( cr );
			cairo_new_sub_path( cr );
			cairo_arc( cr, rx + rw - r, ry + r, r, -G_PI / 2, 0 );
			cairo_arc( cr, rx + rw - r, ry + rh - r, r, 0, G_PI / 2 );
			cairo_arc( cr, rx + r, ry + rh - r, r, G_PI / 2, G_PI );
			cairo_arc( cr, rx + r, ry + r, r, G_PI, 3 * G_PI / 2 );
			cairo_close_path( cr );
			cairo_set_source_rgb( cr, c[0], c[1], c[2] );
			cairo_fill_preserve( cr );
			cairo_set_source_rgba( cr, 1, 1, 1, 0.9 );
			cairo_set_line_width( cr, MAX( 2.0, u * 0.006 ) );
			cairo_stroke( cr );
			show_layout( cr, lh, -tw1 / 2.0, -th1 / 2.0, 0.15, 0.15, 0.15, 1, FALSE );
			sy = rh / 2 + u * 0.04;
		}
		else
			sy = 0;
		if( has_c ) { lc = make_layout( cr, s->tpl_caption, FONT_CAPTION, u * 0.052, W * 0.8, PANGO_ALIGN_CENTER, FALSE, TRUE );
					  show_layout( cr, lc, -W * 0.4, sy, 1, 1, 1, 1, TRUE ); }
		cairo_restore( cr );
		if( has_b ) { lb = make_layout( cr, s->tpl_brand, FONT_CAPTION, u * 0.032, tw, PANGO_ALIGN_CENTER, TRUE, TRUE );
					  show_layout( cr, lb, mx, H - H * 0.06 - layout_height( lb ), 1, 1, 1, 0.95, TRUE ); }
		if( has_k ) { lk = make_layout( cr, s->tpl_credit, FONT_SMALL, u * 0.022, W * 0.8, PANGO_ALIGN_LEFT, FALSE, FALSE );
					  show_layout( cr, lk, W * 0.05, H - H * 0.02 - layout_height( lk ), 1, 1, 1, 0.7, TRUE ); }
		break;
	}

	case 15: /* Polaroid: white frame with the text on the wide bottom border */
	{
		gdouble m = u * 0.055, bt = u * 0.27, inner = W - 2 * m;
		cairo_set_source_rgb( cr, 0.97, 0.96, 0.93 );
		cairo_rectangle( cr, 0, 0, W, m );
		cairo_rectangle( cr, 0, H - bt, W, bt );
		cairo_rectangle( cr, 0, m, m, H - m - bt );
		cairo_rectangle( cr, W - m, m, m, H - m - bt );
		cairo_fill( cr );
		cairo_set_source_rgba( cr, 0, 0, 0, 0.25 );               /* thin edge of the photo */
		cairo_set_line_width( cr, 1.5 );
		cairo_rectangle( cr, m, m, inner, H - m - bt );
		cairo_stroke( cr );
		if( has_h ) { lh = make_layout( cr, s->tpl_headline, FONT_SERIF, u * 0.075, inner, PANGO_ALIGN_CENTER, FALSE, FALSE );
					  hh = layout_height( lh ); }
		if( has_c ) { lc = make_layout( cr, s->tpl_caption, FONT_SMALL, u * 0.038, inner, PANGO_ALIGN_CENTER, FALSE, FALSE );
					  hc = layout_height( lc ); }
		y = H - bt + ( bt - ( hh + hc ) ) / 2 - u * 0.012;
		if( lh ) { show_layout( cr, lh, m, y, 0.15, 0.15, 0.15, 1, FALSE ); y += hh; }
		if( lc ) show_layout( cr, lc, m, y, 0.15, 0.15, 0.15, 0.65, FALSE );
		if( has_b ) { lb = make_layout( cr, s->tpl_brand, FONT_SMALL, u * 0.026, inner, PANGO_ALIGN_RIGHT, TRUE, FALSE );
					  show_layout( cr, lb, m, H - m * 0.2 - layout_height( lb ) - u * 0.01, c[0], c[1], c[2], 0.9, FALSE ); }
		if( has_k ) { lk = make_layout( cr, s->tpl_credit, FONT_SMALL, u * 0.022, inner, PANGO_ALIGN_LEFT, FALSE, FALSE );
					  show_layout( cr, lk, m, H - m * 0.2 - layout_height( lk ) - u * 0.01, 0.15, 0.15, 0.15, 0.55, FALSE ); }
		break;
	}

	case 16: /* Call to action: message and a button */
	{
		gint    bw1 = 0, bh1 = 0;
		gdouble pad = u * 0.04, lum = 0.3 * c[0] + 0.59 * c[1] + 0.11 * c[2];
		bottom_scrim( cr, W, H, H * 0.42, 0.92 );
		if( has_c ) { lc = make_layout( cr, s->tpl_caption, FONT_CAPTION, u * 0.07, tw, PANGO_ALIGN_CENTER, TRUE, TRUE );
					  hc = layout_height( lc ); }
		if( has_h ) { lh = make_layout( cr, s->tpl_headline, FONT_CAPTION, u * 0.052, tw - 2 * pad, PANGO_ALIGN_CENTER, TRUE, TRUE );
					  fit_width( lh, tw - 2 * pad, &bw1, &bh1 ); hh = bh1; }
		{
			gdouble total = hc + ( lc && lh ? H * 0.03 : 0 ) + ( lh ? bh1 + pad : 0 );
			y = H - H * 0.13 - total;
		}
		if( lc ) { show_layout( cr, lc, mx, y, 1, 1, 1, 1, TRUE ); y += hc + H * 0.03; }
		if( lh )
		{
			gdouble rw = bw1 + 2 * pad, rh = bh1 + pad, rx = ( W - rw ) / 2 + r_dx, ry = y + r_dy, r = rh / 2;
			cairo_new_sub_path( cr );
			cairo_arc( cr, rx + rw - r, ry + r, r, -G_PI / 2, G_PI / 2 );
			cairo_arc( cr, rx + r, ry + r, r, G_PI / 2, 3 * G_PI / 2 );
			cairo_close_path( cr );
			cairo_set_source_rgb( cr, c[0], c[1], c[2] );
			cairo_fill( cr );
			if( lum > 0.6 ) show_layout( cr, lh, ( W - bw1 ) / 2.0, y + pad / 2, 0.15, 0.15, 0.15, 1, FALSE );
			else            show_layout( cr, lh, ( W - bw1 ) / 2.0, y + pad / 2, 1, 1, 1, 1, FALSE );
		}
		if( has_b ) { lb = make_layout( cr, s->tpl_brand, FONT_CAPTION, u * 0.034, tw, PANGO_ALIGN_CENTER, FALSE, TRUE );
					  show_layout( cr, lb, mx, H - H * 0.055 - layout_height( lb ), 1, 1, 1, 0.95, TRUE ); }
		if( has_k ) { lk = make_layout( cr, s->tpl_credit, FONT_SMALL, u * 0.022, W * 0.8, PANGO_ALIGN_LEFT, FALSE, FALSE );
					  show_layout( cr, lk, W * 0.05, H - H * 0.015 - layout_height( lk ), 1, 1, 1, 0.65, TRUE ); }
		break;
	}

	case 17: /* Christmas greeting: ornaments, holly, gold and red frame */
	{
		gdouble m = u * 0.035, tw2 = W * 0.72;
		static const gdouble balls[8][4] = {
			{ 0.08, 0.13, 0.034, 0 }, { 0.15, 0.08, 0.026, 1 }, { 0.22, 0.12, 0.030, 2 }, { 0.30, 0.07, 0.020, 0 },
			{ 0.70, 0.07, 0.020, 2 }, { 0.78, 0.12, 0.030, 1 }, { 0.85, 0.08, 0.026, 0 }, { 0.92, 0.13, 0.034, 2 } };
		static const gdouble bc[3][3] = { { 0.85, 0.10, 0.15 }, { 0.95, 0.75, 0.25 }, { 0.12, 0.55, 0.30 } };
		gint k;

		vignette( cr, W, H, 0.20, 0.02, 0.04, 0.78 );
		overlay( cr, W, H, 0.10, 0.02, 0.02, 0.18 );
		cairo_set_line_width( cr, MAX( 3.0, u * 0.014 ) );
		cairo_set_source_rgba( cr, 0.78, 0.08, 0.14, 0.95 );
		cairo_rectangle( cr, m, m, W - 2 * m, H - 2 * m );
		cairo_stroke( cr );
		cairo_set_line_width( cr, MAX( 1.2, u * 0.004 ) );
		cairo_set_source_rgba( cr, c[0], c[1], c[2], 0.95 );
		cairo_rectangle( cr, m * 1.7, m * 1.7, W - 3.4 * m, H - 3.4 * m );
		cairo_stroke( cr );
		for( k = 0; k < 8; k++ )
		{
			const gdouble *bb = bc[(gint)balls[k][3]];
			ornament_ball( cr, W * balls[k][0], H * balls[k][1] + m, u * balls[k][2], bb[0], bb[1], bb[2], m * 1.7 );
		}
		holly_sprig( cr, W * 0.10, H - m * 2.2, u * 0.20, 1 );
		holly_sprig( cr, W * 0.90, H - m * 2.2, u * 0.20, -1 );
		if( has_h ) { lh = make_layout( cr, s->tpl_headline, FONT_SERIF, u * 0.16, tw2, PANGO_ALIGN_CENTER, FALSE, TRUE );
					  hh = layout_height( lh ); }
		if( has_c ) { lc = make_layout( cr, s->tpl_caption, FONT_SERIF, u * 0.05, tw2, PANGO_ALIGN_CENTER, FALSE, FALSE );
					  hc = layout_height( lc ); }
		{
			gdouble orn = ( lh && lc ) ? u * 0.07 : 0;

			y = ( H - ( hh + hc + orn ) ) / 2 + H * 0.03;
			if( lh ) { show_layout( cr, lh, W * 0.14, y, c[0], c[1], c[2], 1, TRUE ); y += hh; }
			if( orn )
			{
				gdouble cx = W / 2 + r_dx, cy = y + orn / 2 + r_dy;

				cairo_set_source_rgba( cr, c[0], c[1], c[2], 1 );
				cairo_rectangle( cr, cx - u * 0.17, cy - u * 0.002, u * 0.13, u * 0.004 );
				cairo_rectangle( cr, cx + u * 0.04, cy - u * 0.002, u * 0.13, u * 0.004 );
				cairo_fill( cr );
				star_shape( cr, cx, cy, u * 0.028, 1, c[0], c[1], c[2] );
				y += orn;
			}
			if( lc ) show_layout( cr, lc, W * 0.14, y, 1, 1, 1, 0.96, TRUE );
		}
		if( has_b ) { lb = make_layout( cr, s->tpl_brand, FONT_SERIF, u * 0.038, tw, PANGO_ALIGN_CENTER, FALSE, FALSE );
					  show_layout( cr, lb, mx, H - m * 2.2 - layout_height( lb ) - u * 0.02, c[0], c[1], c[2], 1, TRUE ); }
		if( has_k ) { lk = make_layout( cr, s->tpl_credit, FONT_SMALL, u * 0.022, W * 0.6, PANGO_ALIGN_LEFT, FALSE, FALSE );
					  show_layout( cr, lk, m * 2.2, H - m * 1.2 - layout_height( lk ), 1, 1, 1, 0.7, FALSE ); }
		break;
	}

	case 18: /* New Year: night blue, gold lines, stars */
	{
		static const gdouble st[10][3] = {
			{ 0.10, 0.14, 0.022 }, { 0.22, 0.08, 0.014 }, { 0.35, 0.16, 0.010 }, { 0.62, 0.09, 0.012 }, { 0.80, 0.15, 0.026 },
			{ 0.90, 0.07, 0.014 }, { 0.12, 0.84, 0.016 }, { 0.30, 0.90, 0.010 }, { 0.74, 0.86, 0.012 }, { 0.90, 0.80, 0.022 } };
		gdouble tw2 = W * 0.78, ly;
		gint k;

		overlay( cr, W, H, 0.02, 0.04, 0.16, 0.62 );
		vignette( cr, W, H, 0.02, 0.03, 0.12, 0.6 );
		for( k = 0; k < 10; k++ )
			star_shape( cr, W * st[k][0], H * st[k][1], u * st[k][2] * 2.2, 0.95, c[0], c[1], c[2] );
		if( has_h ) { lh = make_layout( cr, s->tpl_headline, FONT_HEAD, u * 0.15, tw2, PANGO_ALIGN_CENTER, TRUE, FALSE );
					  hh = layout_height( lh ); }
		if( has_c ) { lc = make_layout( cr, s->tpl_caption, FONT_CAPTION, u * 0.045, tw2, PANGO_ALIGN_CENTER, FALSE, TRUE );
					  hc = layout_height( lc ); }
		y = ( H - ( hh + hc + ( lh && lc ? u * 0.10 : 0 ) ) ) / 2;
		ly = y - u * 0.035;
		cairo_set_source_rgba( cr, c[0], c[1], c[2], 1 );
		cairo_rectangle( cr, W / 2 - u * 0.30 + r_dx, ly + r_dy, u * 0.60, MAX( 2.0, u * 0.005 ) );
		cairo_fill( cr );
		if( lh ) { show_layout( cr, lh, W * 0.11, y, c[0], c[1], c[2], 1, TRUE ); y += hh + u * 0.04; }
		if( lh && lc )
		{
			cairo_set_source_rgba( cr, c[0], c[1], c[2], 1 );
			cairo_rectangle( cr, W / 2 - u * 0.30 + r_dx, y + r_dy, u * 0.60, MAX( 2.0, u * 0.005 ) );
			cairo_fill( cr );
			y += u * 0.06;
		}
		if( lc ) show_layout( cr, lc, W * 0.11, y, 1, 1, 1, 0.95, TRUE );
		if( has_b ) { lb = make_layout( cr, s->tpl_brand, FONT_SERIF, u * 0.04, tw, PANGO_ALIGN_CENTER, FALSE, FALSE );
					  show_layout( cr, lb, mx, H - H * 0.09 - layout_height( lb ), c[0], c[1], c[2], 1, TRUE ); }
		if( has_k ) { lk = make_layout( cr, s->tpl_credit, FONT_SMALL, u * 0.022, W * 0.6, PANGO_ALIGN_LEFT, FALSE, FALSE );
					  show_layout( cr, lk, W * 0.05, H - H * 0.02 - layout_height( lk ), 1, 1, 1, 0.7, FALSE ); }
		break;
	}

	case 19: /* Birthday: bunting on top, balloons at the bottom corners */
	{
		static const gdouble fc[6][3] = { { 0.95, 0.25, 0.35 }, { 1.0, 0.78, 0.15 }, { 0.2, 0.75, 0.45 },
										  { 0.25, 0.55, 0.95 }, { 0.9, 0.4, 0.8 }, { 1.0, 0.55, 0.15 } };
		gdouble tw2 = W * 0.80, fw = W / 12.0;
		gint k;

		overlay( cr, W, H, 0.25, 0.04, 0.30, 0.45 );
		bottom_scrim( cr, W, H, H * 0.5, 0.35 );
		/* bunting */
		cairo_set_source_rgba( cr, 1, 1, 1, 0.8 );
		cairo_set_line_width( cr, MAX( 1.5, u * 0.004 ) );
		cairo_move_to( cr, 0, H * 0.025 );
		cairo_curve_to( cr, W * 0.3, H * 0.11, W * 0.7, H * 0.11, W, H * 0.025 );
		cairo_stroke( cr );
		for( k = 0; k < 12; k++ )
		{
			gdouble q = ( k + 0.5 ) / 12, mq = 1 - q;
			gdouble fx = mq * mq * mq * 0 + 3 * mq * mq * q * W * 0.3 + 3 * mq * q * q * W * 0.7 + q * q * q * W;
			gdouble fy = mq * mq * mq * H * 0.025 + 3 * mq * mq * q * H * 0.11 + 3 * mq * q * q * H * 0.11 + q * q * q * H * 0.025;
			const gdouble *fcol = fc[k % 6];

			cairo_move_to( cr, fx - fw * 0.42, fy );
			cairo_line_to( cr, fx + fw * 0.42, fy );
			cairo_line_to( cr, fx, fy + fw * 0.85 );
			cairo_close_path( cr );
			cairo_set_source_rgb( cr, fcol[0], fcol[1], fcol[2] );
			cairo_fill( cr );
		}
		party_balloon( cr, W * 0.08, H * 0.76, u * 0.075, 0.95, 0.25, 0.35 );
		party_balloon( cr, W * 0.15, H * 0.70, u * 0.062, 1.0, 0.78, 0.15 );
		party_balloon( cr, W * 0.045, H * 0.64, u * 0.055, 0.25, 0.55, 0.95 );
		party_balloon( cr, W * 0.92, H * 0.76, u * 0.075, 0.2, 0.75, 0.45 );
		party_balloon( cr, W * 0.85, H * 0.70, u * 0.062, 0.9, 0.4, 0.8 );
		party_balloon( cr, W * 0.955, H * 0.64, u * 0.055, 1.0, 0.55, 0.15 );
		if( has_h ) { lh = make_layout( cr, s->tpl_headline, FONT_CAPTION, u * 0.12, tw2, PANGO_ALIGN_CENTER, TRUE, TRUE );
					  hh = layout_height( lh ); }
		if( has_c ) { lc = make_layout( cr, s->tpl_caption, FONT_CAPTION, u * 0.052, tw2, PANGO_ALIGN_CENTER, FALSE, TRUE );
					  hc = layout_height( lc ); }
		y = ( H - ( hh + hc + ( lh && lc ? H * 0.025 : 0 ) ) ) / 2 + H * 0.04;
		if( lh ) { show_layout( cr, lh, W * 0.10, y, c[0], c[1], c[2], 1, TRUE ); y += hh + H * 0.025; }
		if( lc ) show_layout( cr, lc, W * 0.10, y, 1, 1, 1, 1, TRUE );
		if( has_b ) { lb = make_layout( cr, s->tpl_brand, FONT_CAPTION, u * 0.034, tw, PANGO_ALIGN_CENTER, FALSE, TRUE );
					  show_layout( cr, lb, mx, H - H * 0.07 - layout_height( lb ), 1, 1, 1, 0.95, TRUE ); }
		if( has_k ) { lk = make_layout( cr, s->tpl_credit, FONT_SMALL, u * 0.022, W * 0.6, PANGO_ALIGN_LEFT, FALSE, FALSE );
					  show_layout( cr, lk, W * 0.05, H - H * 0.02 - layout_height( lk ), 1, 1, 1, 0.7, FALSE ); }
		break;
	}

	case 8: /* Rolling credits */
		render_credits( cr, W, H, s );
		break;

	case 7: /* References / notes: light card with dark text */
	{
		gdouble cx = W * 0.09, cw = W * 0.82;

		overlay( cr, W, H, 0.97, 0.97, 0.95, 0.96 );
		cairo_set_source_rgba( cr, c[0], c[1], c[2], 1 );
		cairo_rectangle( cr, 0, 0, W, H * 0.014 );
		cairo_fill( cr );
		y = H * 0.12;
		if( has_h )
		{
			lh = make_layout( cr, s->tpl_headline, FONT_HEAD, u * 0.085, cw, PANGO_ALIGN_LEFT, TRUE, FALSE );
			hh = layout_height( lh );
			show_layout( cr, lh, cx, y, c[0], c[1], c[2], 1, FALSE );
			y += hh + H * 0.02;
			cairo_set_source_rgba( cr, c[0], c[1], c[2], 1 );
			cairo_rectangle( cr, cx + r_dx, y + r_dy, W * 0.12, 4 );
			cairo_fill( cr );
			y += H * 0.03;
		}
		if( has_c )
		{
			lc = make_layout( cr, s->tpl_caption, "Liberation Sans,DejaVu Sans,Sans", u * 0.042, cw, PANGO_ALIGN_LEFT, FALSE, FALSE );
			show_layout( cr, lc, cx, y, 0.15, 0.15, 0.17, 1, FALSE );
		}
		if( has_b ) { lb = make_layout( cr, s->tpl_brand, FONT_CAPTION, u * 0.03, cw, PANGO_ALIGN_LEFT, FALSE, TRUE );
					  show_layout( cr, lb, cx, H - H * 0.075 - layout_height( lb ), c[0], c[1], c[2], 1, FALSE ); }
		if( has_k ) { lk = make_layout( cr, s->tpl_credit, FONT_SMALL, u * 0.024, cw, PANGO_ALIGN_LEFT, FALSE, FALSE );
					  show_layout( cr, lk, cx, H - H * 0.03 - layout_height( lk ), 0.4, 0.4, 0.42, 1, FALSE ); }
		break;
	}
	}

	if( lh ) g_object_unref( lh );
	if( lc ) g_object_unref( lc );
	if( lb ) g_object_unref( lb );
	if( lk ) g_object_unref( lk );
	cairo_restore( cr );
}

/* Rolling credits: "Role - Name" entries separated by ';' */
static void
render_credits( cairo_t *cr, gdouble W, gdouble H, const slide_struct *s )
{
	gdouble       u = MIN( W, H * 0.62 ), y = 0, total, top;
	gdouble       cw = W * 0.84, x = W * 0.08;
	const gdouble *c = s->tpl_color;
	gchar       **items = NULL;
	gint          i;
	GPtrArray    *ls = g_ptr_array_new();   /* layouts, in order */
	GArray       *gap = g_array_new( FALSE, FALSE, sizeof( gdouble ) );
	GArray       *kind = g_array_new( FALSE, FALSE, sizeof( gint ) );
	gdouble       p = tpl_progress;

	overlay( cr, W, H, 0, 0, 0, 0.86 );

#define ADD( L, G, K ) do { PangoLayout *_l = (L); gdouble _g = (G); gint _k = (K); \
	g_ptr_array_add( ls, _l ); g_array_append_val( gap, _g ); g_array_append_val( kind, _k ); } while( 0 )

	if( ! empty( s->tpl_headline ) )
		ADD( make_layout( cr, s->tpl_headline, FONT_HEAD, u * 0.10, cw, PANGO_ALIGN_CENTER, TRUE, FALSE ), H * 0.07, 0 );
	if( ! empty( s->tpl_caption ) )
	{
		items = g_strsplit( s->tpl_caption, ";", -1 );
		for( i = 0; items[i]; i++ )
		{
			gchar *it = g_strstrip( items[i] );
			gchar *sep = strstr( it, " - " );

			if( ! *it )
				continue;
			if( sep )
			{
				gchar *role = g_strndup( it, sep - it );
				ADD( make_layout( cr, role, FONT_SMALL, u * 0.034, cw, PANGO_ALIGN_CENTER, TRUE, FALSE ), H * 0.045, 1 );
				ADD( make_layout( cr, sep + 3, FONT_CAPTION, u * 0.058, cw, PANGO_ALIGN_CENTER, FALSE, TRUE ), H * 0.004, 2 );
				g_free( role );
			}
			else
				ADD( make_layout( cr, it, FONT_CAPTION, u * 0.058, cw, PANGO_ALIGN_CENTER, FALSE, TRUE ), H * 0.045, 2 );
		}
	}
	if( ! empty( s->tpl_brand ) )
		ADD( make_layout( cr, s->tpl_brand, FONT_HEAD, u * 0.075, cw, PANGO_ALIGN_CENTER, TRUE, FALSE ), H * 0.09, 0 );
	if( ! empty( s->tpl_credit ) )
		ADD( make_layout( cr, s->tpl_credit, FONT_SMALL, u * 0.03, cw, PANGO_ALIGN_CENTER, FALSE, FALSE ), H * 0.03, 3 );
#undef ADD

	total = 0;
	for( i = 0; i < (gint)ls->len; i++ )
		total += g_array_index( gap, gdouble, i ) + layout_height( g_ptr_array_index( ls, i ) );

	/* Still: block centred. Playing: from just below the frame to just above it. */
	top = p < 0 ? ( H - total ) / 2 : H - p * ( H + total );
	y = top;
	for( i = 0; i < (gint)ls->len; i++ )
	{
		PangoLayout *l = g_ptr_array_index( ls, i );
		gint         k = g_array_index( kind, gint, i );

		y += g_array_index( gap, gdouble, i );
		if( y + layout_height( l ) > 0 && y < H )
		{
			if( k == 0 )      show_layout( cr, l, x, y, c[0], c[1], c[2], 1, FALSE );
			else if( k == 1 ) show_layout( cr, l, x, y, 1, 1, 1, 0.6, FALSE );
			else if( k == 2 ) show_layout( cr, l, x, y, 1, 1, 1, 1, FALSE );
			else              show_layout( cr, l, x, y, 1, 1, 1, 0.6, FALSE );
		}
		y += layout_height( l );
		g_object_unref( l );
	}
	g_ptr_array_free( ls, TRUE );
	g_array_free( gap, TRUE );
	g_array_free( kind, TRUE );
	g_strfreev( items );
}

void
img_template_render_alpha( cairo_t *cr, gint w, gint h,
						   const slide_struct *slide, gdouble alpha )
{
	if( ! slide || slide->tpl_id < 1 || alpha <= 0.0 )
		return;
	/* Animated titles come and go by themselves, not with the transition */
	if( slide->tpl_anim != 4 )
		return;
	if( alpha >= 1.0 )
	{
		img_template_render( cr, w, h, slide );
		return;
	}
	cairo_push_group( cr );
	img_template_render( cr, w, h, slide );
	cairo_pop_group_to_source( cr );
	cairo_paint_with_alpha( cr, alpha );
}

/* ---- side panel ---------------------------------------------------------- */

/* ---- title layers ------------------------------------------------------------ */

static GPtrArray *layers = NULL;     /* ImgLayer *, in no particular order */
static gint       layer_sel = -1;

static void
layers_ensure( void )
{
	if( ! layers )
		layers = g_ptr_array_new();
}

gint
img_layers_count( void )
{
	return( layers ? (gint)layers->len : 0 );
}

ImgLayer *
img_layer_nth( gint i )
{
	return( layers && i >= 0 && i < (gint)layers->len ? g_ptr_array_index( layers, i ) : NULL );
}

static void
holder_free( slide_struct *s )
{
	if( ! s )
		return;
	g_free( s->tpl_headline );
	g_free( s->tpl_caption );
	g_free( s->tpl_brand );
	g_free( s->tpl_credit );
	g_free( s->tpl_font );
	g_free( s );
}

static void
layer_free( ImgLayer *l )
{
	holder_free( l->s );
	g_free( l );
}

void
img_layers_clear( void )
{
	layers_ensure();
	while( layers->len )
	{
		layer_free( g_ptr_array_index( layers, layers->len - 1 ) );
		g_ptr_array_remove_index( layers, layers->len - 1 );
	}
	layer_sel = -1;
}

/* TRUE if track @lane is free over [a, b) (ignoring layer @skip) */
static gboolean
lane_free_at( gint lane, gdouble a, gdouble b, gint skip )
{
	guint i;

	for( i = 0; layers && i < layers->len; i++ )
	{
		ImgLayer *l = g_ptr_array_index( layers, i );
		if( (gint)i == skip || l->lane != lane )
			continue;
		if( a < l->start + l->dur - 0.001 && b > l->start + 0.001 )
			return( FALSE );
	}
	return( TRUE );
}

void
img_layer_fit_lane( gint i )
{
	ImgLayer *l = img_layer_nth( i );
	gint      k;

	if( ! l || lane_free_at( l->lane, l->start, l->start + l->dur, i ) )
		return;
	for( k = 0; k < IMG_TITLE_LANES; k++ )
		if( lane_free_at( k, l->start, l->start + l->dur, i ) )
		{
			l->lane = k;
			return;
		}
}

static gint
layer_append( slide_struct *holder, gdouble start, gdouble dur, gint lane, slide_struct *clip )
{
	ImgLayer *l = g_new0( ImgLayer, 1 );

	layers_ensure();
	l->s = holder;
	l->start = MAX( 0, start );
	l->dur = MAX( 0.2, dur );
	l->lane = CLAMP( lane, 0, IMG_TITLE_LANES - 1 );
	l->clip = clip;
	g_ptr_array_add( layers, l );
	img_layer_fit_lane( (gint)layers->len - 1 );
	return( (gint)layers->len - 1 );
}

gint
img_layer_add( img_window_struct *img, gint tpl_id, gdouble start, gdouble dur, gint lane )
{
	slide_struct *h = g_new0( slide_struct, 1 );
	gint          i;

	h->tpl_id = tpl_id;
	if( tpl_id > 0 && tpl_id != IMG_TPL_CLIP_CAPTION )
		img_template_apply_defaults( h );
	i = layer_append( h, start, dur, lane, NULL );
	if( img )
		img_taint_project( img );
	return( i );
}

static slide_struct *
holder_copy( const slide_struct *s )
{
	slide_struct *h = g_new0( slide_struct, 1 );

	h->tpl_id = s->tpl_id;
	h->tpl_headline = g_strdup( s->tpl_headline );
	h->tpl_caption = g_strdup( s->tpl_caption );
	h->tpl_brand = g_strdup( s->tpl_brand );
	h->tpl_credit = g_strdup( s->tpl_credit );
	memcpy( h->tpl_color, s->tpl_color, sizeof( h->tpl_color ) );
	h->tpl_color_set = s->tpl_color_set;
	h->tpl_font = g_strdup( s->tpl_font );
	h->tpl_scale = s->tpl_scale;
	memcpy( h->tpl_txt, s->tpl_txt, sizeof( h->tpl_txt ) );
	h->tpl_txt_set = s->tpl_txt_set;
	h->tpl_anim = s->tpl_anim;
	h->tpl_effect = s->tpl_effect;
	h->tpl_dx = s->tpl_dx;
	h->tpl_dy = s->tpl_dy;
	h->tpl_mx = s->tpl_mx;
	h->tpl_my = s->tpl_my;
	return( h );
}

gint
img_layer_duplicate( img_window_struct *img, gint i, gdouble start )
{
	ImgLayer *l = img_layer_nth( i );
	gint      n;

	if( ! l )
		return( -1 );
	n = layer_append( holder_copy( l->s ), start, l->dur, l->lane, l->clip );
	if( img )
		img_taint_project( img );
	return( n );
}

/* Razor: two layers, the second starting at @t */
gint
img_layer_split( img_window_struct *img, gint i, gdouble t )
{
	ImgLayer *l = img_layer_nth( i ), *n;
	gint      k;
	gdouble   end;

	if( ! l || t < l->start + 0.2 || t > l->start + l->dur - 0.2 )
		return( -1 );
	end = l->start + l->dur;
	l->dur = t - l->start;
	k = layer_append( holder_copy( l->s ), t, end - t, l->lane, l->clip );
	n = img_layer_nth( k );
	n->lane = l->lane;        /* same track: they touch, they do not overlap */
	if( img )
		img_taint_project( img );
	return( k );
}

void
img_layer_remove( img_window_struct *img, gint i )
{
	ImgLayer *l = img_layer_nth( i );

	if( ! l )
		return;
	g_ptr_array_remove_index( layers, i );
	layer_free( l );
	if( layer_sel == i )
		layer_sel = -1;
	else if( layer_sel > i )
		layer_sel--;
	if( img )
	{
		img_taint_project( img );
		img_template_ui_update( img );
		gtk_widget_queue_draw( img->image_area );
	}
}

void
img_layers_forget_slide( slide_struct *slide )
{
	gint i;

	for( i = img_layers_count() - 1; i >= 0; i-- )
		if( img_layer_nth( i )->clip == slide )
			img_layer_remove( NULL, i );
}

const gchar *
img_layer_label( const ImgLayer *l )
{
	const slide_struct *t = l->clip ? l->clip : l->s;

	if( l->s->tpl_id == IMG_TPL_CLIP_CAPTION )
	{
		if( t->video_lower1 && *t->video_lower1 )
			return( t->video_lower1 );
		if( t->video_mark && *t->video_mark )
			return( t->video_mark );
		return( _("Clip caption") );
	}
	if( l->s->tpl_headline && *l->s->tpl_headline )
		return( l->s->tpl_headline );
	return( img_template_name( l->s->tpl_id ) );
}

gint
img_layer_selected( void )
{
	return( layer_sel < img_layers_count() ? layer_sel : -1 );
}

void
img_layer_select( img_window_struct *img, gint i )
{
	layer_sel = img_layer_nth( i ) ? i : -1;
	if( img )
	{
		img_template_ui_update( img );
		gtk_widget_queue_draw( img->image_area );
	}
	img_timeline_refresh();
}

/* span of a slide: start of its transition, end of its still part */
static void
slide_span( img_window_struct *img, slide_struct *s, gdouble *a, gdouble *still, gdouble *b )
{
	*a = img_slide_start_time( img, s );
	*still = *a + ( s->render ? s->speed : 0 );
	*b = *still + s->duration;
}

/* After a slide is chosen: keep the selected title if it shows over that
 * slide, otherwise pick the first one that does (clip captions excluded). */
void
img_layer_select_for_slide( img_window_struct *img, slide_struct *slide )
{
	gdouble a, st, b;
	ImgLayer *l = img_layer_nth( layer_sel );
	guint   i;

	if( ! slide )
	{
		layer_sel = -1;
		return;
	}
	slide_span( img, slide, &a, &st, &b );
	if( l && l->start < b && l->start + l->dur > a )
		return;
	layer_sel = -1;
	for( i = 0; layers && i < layers->len; i++ )
	{
		l = g_ptr_array_index( layers, i );
		if( l->s->tpl_id != IMG_TPL_CLIP_CAPTION && l->start < b - 0.01 && l->start + l->dur > st + 0.01 )
		{
			layer_sel = (gint)i;
			break;
		}
	}
}

slide_struct *
img_template_target( img_window_struct *img )
{
	ImgLayer *l = img_layer_nth( layer_sel );
	(void)img;
	return( l && l->s->tpl_id != IMG_TPL_CLIP_CAPTION ? l->s : NULL );
}

static gint
layer_cmp_lane( gconstpointer a, gconstpointer b )
{
	const ImgLayer *x = *(ImgLayer * const *)a, *y = *(ImgLayer * const *)b;
	return( x->lane - y->lane );
}

/* layers in drawing order (T1 first, T2 on top) */
static GPtrArray *
layers_by_lane( void )
{
	GPtrArray *o = g_ptr_array_new();
	guint      i;

	for( i = 0; layers && i < layers->len; i++ )
		g_ptr_array_add( o, g_ptr_array_index( layers, i ) );
	g_ptr_array_sort( o, layer_cmp_lane );
	return( o );
}

static void
layer_draw( cairo_t *cr, gint w, gint h, ImgLayer *l, gdouble lt, gboolean whole )
{
	if( l->s->tpl_id == IMG_TPL_CLIP_CAPTION )
	{
		/* the lower third of a clip, moved where it was dragged */
		if( l->clip )
		{
			gdouble ct = whole ? MAX( 1.5, MIN( lt, l->dur - 1.0 ) ) : lt;

			/* each part where it was dragged */
			cairo_save( cr );
			cairo_translate( cr, l->s->tpl_dx * w, l->s->tpl_dy * h );
			img_video_draw_caption_part( cr, w, h, l->clip, ct, l->dur, 1 );
			cairo_restore( cr );
			cairo_save( cr );
			cairo_translate( cr, l->s->tpl_mx * w, l->s->tpl_my * h );
			img_video_draw_caption_part( cr, w, h, l->clip, ct, l->dur, 2 );
			cairo_restore( cr );
		}
		return;
	}
	if( whole )
	{
		img_template_set_progress( -1 );
		img_template_render( cr, w, h, l->s );
		return;
	}
	img_template_set_progress( CLAMP( lt / MAX( 0.1, l->dur ), 0, 1 ) );
	img_template_set_time( lt, l->dur );
	img_template_render( cr, w, h, l->s );
	img_template_set_time( -1, 0 );
}

/* Tells the preview where layer @l is, so it can be dragged */
static void
layer_hit( cairo_t *cr, gint w, gint h, ImgLayer *l, gdouble te )
{
	gint i, idx = -1;

	for( i = 0; i < img_layers_count(); i++ )
		if( img_layer_nth( i ) == l )
			idx = i;
	if( idx < 0 )
		return;
	if( l->s->tpl_id == IMG_TPL_CLIP_CAPTION )
	{
		/* draw each part again where nobody sees it, to learn its extent */
		gdouble lt = ( te >= l->start && te < l->start + l->dur ) ? te - l->start : 1.5;
		gdouble ct = MAX( 1.5, MIN( lt, l->dur - 1.0 ) );
		gint    part;

		if( ! l->clip )
			return;
		for( part = 1; part <= 2; part++ )
		{
			cairo_surface_t *rec = cairo_recording_surface_create( CAIRO_CONTENT_COLOR_ALPHA, NULL );
			cairo_t *rc = cairo_create( rec );
			gdouble x, y, bw, bh;

			if( part == 1 )
				cairo_translate( rc, l->s->tpl_dx * w, l->s->tpl_dy * h );
			else
				cairo_translate( rc, l->s->tpl_mx * w, l->s->tpl_my * h );
			img_video_draw_caption_part( rc, w, h, l->clip, ct, l->dur, part );
			cairo_destroy( rc );
			cairo_recording_surface_ink_extents( rec, &x, &y, &bw, &bh );
			cairo_surface_destroy( rec );
			if( bw > 0 && bh > 0 )
				img_canvas_add( part == 1 ? IMG_CANVAS_TITLE : IMG_CANVAS_MARK, idx, x, y, bw, bh, FALSE );
		}
		return;
	}
	(void)cr;
	if( bb_any )
		img_canvas_add( IMG_CANVAS_TITLE, idx, bb_x0, bb_y0, bb_x1 - bb_x0, bb_y1 - bb_y0, TRUE );
}

void
img_layers_render( cairo_t *cr, gint w, gint h, gdouble t )
{
	GPtrArray *o;
	guint      i;

	if( ! img_layers_count() )
		return;
	o = layers_by_lane();
	for( i = 0; i < o->len; i++ )
	{
		ImgLayer *l = g_ptr_array_index( o, i );
		if( t >= l->start && t < l->start + l->dur )
			layer_draw( cr, w, h, l, t - l->start, FALSE );
	}
	g_ptr_array_free( o, TRUE );
	img_template_set_progress( -1 );
}

/* Editing view: the titles at the marked time when it falls on this slide,
 * otherwise at the start of its still part; the selected title is always shown
 * if it plays over the slide, so what is being edited is visible. */
void
img_layers_render_edit( img_window_struct *img, cairo_t *cr, gint w, gint h )
{
	GPtrArray *o;
	gdouble    a, st, b, te, cur = img_timeline_cursor();
	ImgLayer  *sel = img_layer_nth( layer_sel );
	guint      i;

	if( ! img->current_slide || ! img_layers_count() )
		return;
	slide_span( img, img->current_slide, &a, &st, &b );
	te = ( cur >= a && cur < b ) ? cur : st + 0.05;
	if( sel && sel->start < b && sel->start + sel->dur > a && ! ( te >= sel->start && te < sel->start + sel->dur ) )
		te = sel->start + MIN( 0.05, sel->dur / 2 );
	o = layers_by_lane();
	for( i = 0; i < o->len; i++ )
	{
		ImgLayer *l = g_ptr_array_index( o, i );
		gboolean shown = FALSE;

		if( te >= l->start && te < l->start + l->dur )
		{
			layer_draw( cr, w, h, l, te - l->start, TRUE );
			shown = TRUE;
		}
		else if( l->clip && l->clip == img->current_slide )
		{
			layer_draw( cr, w, h, l, 1.5, TRUE );   /* the clip's own lower third, while it is edited */
			shown = TRUE;
		}
		if( shown && img_canvas_collecting() )
			layer_hit( cr, w, h, l, te );
	}
	g_ptr_array_free( o, TRUE );
	img_template_set_progress( -1 );
}

/* ---- clip captions ----------------------------------------------------------- */

static gint
caption_of( slide_struct *clip )
{
	gint i;

	for( i = 0; i < img_layers_count(); i++ )
		if( img_layer_nth( i )->clip == clip && img_layer_nth( i )->s->tpl_id == IMG_TPL_CLIP_CAPTION )
			return( i );
	return( -1 );
}

static gboolean
has_caption_text( slide_struct *s )
{
	return( ( s->video_lower1 && *s->video_lower1 ) || ( s->video_lower2 && *s->video_lower2 ) ||
			( s->video_mark && *s->video_mark ) );
}

/* The texts of the clip's lower third changed: create its layer (at the start
 * of the clip, about 6 s, as before) or remove it when all texts are empty. */
void
img_layer_clip_caption_sync( img_window_struct *img, slide_struct *clip )
{
	gint i = caption_of( clip );

	if( ! clip || ! clip->video_path )
		return;
	if( ! has_caption_text( clip ) )
	{
		if( i >= 0 )
			img_layer_remove( img, i );
	}
	else if( i < 0 )
	{
		gdouble a, st, b;

		slide_span( img, clip, &a, &st, &b );
		i = layer_append( g_new0( slide_struct, 1 ), st, MIN( 6.2, MAX( 0.5, b - st ) ), 0, clip );
		img_layer_nth( i )->s->tpl_id = IMG_TPL_CLIP_CAPTION;
	}
	img_timeline_refresh();
}

/* ---- project file -------------------------------------------------------------- */

/* End of the slideshow (s): where the layers of an imported project go */
gdouble
img_layers_time_end( img_window_struct *img )
{
	GtkTreeModel *m = GTK_TREE_MODEL( img->thumbnail_model );
	GtkTreeIter   it;
	gdouble       t = 0;

	if( gtk_tree_model_get_iter_first( m, &it ) )
		do
		{
			slide_struct *c = NULL;
			gtk_tree_model_get( m, &it, 1, &c, -1 );
			t += ( c->render ? c->speed : 0 ) + c->duration;
		}
		while( gtk_tree_model_iter_next( m, &it ) );
	return( t );
}

static void
fields_save( GKeyFile *kf, const gchar *g, const slide_struct *e )
{
	g_key_file_set_integer( kf, g, "template", e->tpl_id );
	g_key_file_set_string( kf, g, "template headline", e->tpl_headline ? e->tpl_headline : "" );
	g_key_file_set_string( kf, g, "template caption",  e->tpl_caption  ? e->tpl_caption  : "" );
	g_key_file_set_string( kf, g, "template brand",    e->tpl_brand    ? e->tpl_brand    : "" );
	g_key_file_set_string( kf, g, "template credit",   e->tpl_credit   ? e->tpl_credit   : "" );
	if( e->tpl_color_set )
		g_key_file_set_double_list( kf, g, "template color", (gdouble *)e->tpl_color, 3 );
	if( e->tpl_font && *e->tpl_font )
		g_key_file_set_string( kf, g, "template font", e->tpl_font );
	if( e->tpl_scale > 0 && e->tpl_scale != 1.0 )
		g_key_file_set_double( kf, g, "template scale", e->tpl_scale );
	if( e->tpl_txt_set )
		g_key_file_set_double_list( kf, g, "template text color", (gdouble *)e->tpl_txt, 3 );
	if( e->tpl_anim )
		g_key_file_set_integer( kf, g, "template animation", e->tpl_anim );
	if( e->tpl_effect )
		g_key_file_set_integer( kf, g, "template effect", e->tpl_effect );
	if( e->tpl_dx != 0 || e->tpl_dy != 0 )
	{
		gdouble off[2] = { e->tpl_dx, e->tpl_dy };
		g_key_file_set_double_list( kf, g, "template offset", off, 2 );
	}
	if( e->tpl_mx != 0 || e->tpl_my != 0 )
	{
		gdouble off[2] = { e->tpl_mx, e->tpl_my };
		g_key_file_set_double_list( kf, g, "mark offset", off, 2 );
	}
}

static void
fields_load( GKeyFile *kf, const gchar *g, slide_struct *e )
{
	gsize    n = 0;
	gdouble *v;

	e->tpl_id = g_key_file_get_integer( kf, g, "template", NULL );
	e->tpl_headline = g_key_file_get_string( kf, g, "template headline", NULL );
	e->tpl_caption = g_key_file_get_string( kf, g, "template caption", NULL );
	e->tpl_brand = g_key_file_get_string( kf, g, "template brand", NULL );
	e->tpl_credit = g_key_file_get_string( kf, g, "template credit", NULL );
	v = g_key_file_get_double_list( kf, g, "template color", &n, NULL );
	if( v && n == 3 )
	{
		memcpy( e->tpl_color, v, sizeof( e->tpl_color ) );
		e->tpl_color_set = TRUE;
	}
	g_free( v );
	e->tpl_font = g_key_file_get_string( kf, g, "template font", NULL );
	if( g_key_file_has_key( kf, g, "template scale", NULL ) )
		e->tpl_scale = g_key_file_get_double( kf, g, "template scale", NULL );
	v = g_key_file_get_double_list( kf, g, "template text color", &n, NULL );
	if( v && n == 3 )
	{
		memcpy( e->tpl_txt, v, sizeof( e->tpl_txt ) );
		e->tpl_txt_set = TRUE;
	}
	g_free( v );
	e->tpl_anim = g_key_file_get_integer( kf, g, "template animation", NULL );
	e->tpl_effect = g_key_file_get_integer( kf, g, "template effect", NULL );
	v = g_key_file_get_double_list( kf, g, "template offset", &n, NULL );
	if( v && n == 2 )
	{
		e->tpl_dx = v[0];
		e->tpl_dy = v[1];
	}
	g_free( v );
	v = g_key_file_get_double_list( kf, g, "mark offset", &n, NULL );
	if( v && n == 2 )
	{
		e->tpl_mx = v[0];
		e->tpl_my = v[1];
	}
	g_free( v );
}

/* index (1..) of a slide in the list, or 0 */
static gint
slide_index( img_window_struct *img, slide_struct *s )
{
	GtkTreeModel *m = GTK_TREE_MODEL( img->thumbnail_model );
	GtkTreeIter   it;
	gint          n = 1;

	if( s && gtk_tree_model_get_iter_first( m, &it ) )
		do
		{
			slide_struct *c = NULL;
			gtk_tree_model_get( m, &it, 1, &c, -1 );
			if( c == s )
				return( n );
			n++;
		}
		while( gtk_tree_model_iter_next( m, &it ) );
	return( 0 );
}

static slide_struct *
slide_at( img_window_struct *img, gint n )
{
	GtkTreeIter   it;
	slide_struct *s = NULL;

	if( n > 0 && gtk_tree_model_iter_nth_child( GTK_TREE_MODEL( img->thumbnail_model ), &it, NULL, n - 1 ) )
		gtk_tree_model_get( GTK_TREE_MODEL( img->thumbnail_model ), &it, 1, &s, -1 );
	return( s );
}

void
img_layers_save( img_window_struct *img, GKeyFile *kf )
{
	gint i, n = 0;

	for( i = 0; i < img_layers_count(); i++ )
	{
		ImgLayer *l = img_layer_nth( i );
		gchar    *g;

		if( l->s->tpl_id < 1 )
			continue;
		n++;
		g = g_strdup_printf( "layer %d", n );
		fields_save( kf, g, l->s );
		g_key_file_set_double( kf, g, "start", l->start );
		g_key_file_set_double( kf, g, "length", l->dur );
		g_key_file_set_integer( kf, g, "track", l->lane + 1 );
		if( l->clip )
			g_key_file_set_integer( kf, g, "clip", slide_index( img, l->clip ) );
		g_free( g );
	}
	g_key_file_set_integer( kf, "layers", "number", n );
}

void
img_layers_load( img_window_struct *img, GKeyFile *kf, gdouble toff, gint soff )
{
	gint i, n = g_key_file_get_integer( kf, "layers", "number", NULL );

	layers_ensure();
	for( i = 1; i <= n; i++ )
	{
		gchar        *g = g_strdup_printf( "layer %d", i );
		slide_struct *h = g_new0( slide_struct, 1 ), *clip = NULL;
		gint          k;

		fields_load( kf, g, h );
		if( g_key_file_has_key( kf, g, "clip", NULL ) )
			clip = slide_at( img, soff + g_key_file_get_integer( kf, g, "clip", NULL ) );
		if( h->tpl_id < 1 || ( h->tpl_id == IMG_TPL_CLIP_CAPTION && ! clip ) )
		{
			holder_free( h );
			g_free( g );
			continue;
		}
		k = layer_append( h, toff + g_key_file_get_double( kf, g, "start", NULL ),
						  g_key_file_get_double( kf, g, "length", NULL ),
						  g_key_file_get_integer( kf, g, "track", NULL ) - 1, clip );
		(void)k;
		g_free( g );
	}
}

/* Projects of the earlier versions kept one template inside each slide and
 * drew the lower third of the clips by themselves: both become layers. */
void
img_layers_migrate( img_window_struct *img, gint soff )
{
	GtkTreeModel *m = GTK_TREE_MODEL( img->thumbnail_model );
	GtkTreeIter   it;

	layers_ensure();
	if( ! gtk_tree_model_iter_nth_child( m, &it, NULL, soff ) )
		return;
	do
	{
		slide_struct *s = NULL;
		gdouble       a, st, b;

		gtk_tree_model_get( m, &it, 1, &s, -1 );
		slide_span( img, s, &a, &st, &b );
		if( s->video_path && has_caption_text( s ) )
		{
			gint i = layer_append( g_new0( slide_struct, 1 ), st, MIN( 6.2, MAX( 0.5, b - st ) ), 0, s );
			img_layer_nth( i )->s->tpl_id = IMG_TPL_CLIP_CAPTION;
		}
		if( s->tpl_id > 0 )
		{
			gdouble t0 = CLAMP( s->tpl_t0, 0, MAX( 0, s->duration - 0.5 ) );
			gdouble en = s->tpl_dur > 0 ? MIN( s->duration, t0 + s->tpl_dur ) : s->duration;
			slide_struct *h = holder_copy( s );

			layer_append( h, st + t0, MAX( 0.5, en - t0 ), 0, NULL );
			s->tpl_id = 0;
		}
	}
	while( gtk_tree_model_iter_next( m, &it ) );
}

static gboolean tpl_updating = FALSE;
static GtkWidget *tpl_combo, *tpl_entry[4], *tpl_color_btn, *tpl_box;
/* template id shown in each row of the combo (row 0 is "None") */
static gint tpl_row_id[64];
static gint tpl_rows = 0;

/* Lists the templates of the current video category, plus the one the slide
 * already uses if it belongs to another category. */
static void
tpl_fill_combo( gint extra_id )
{
	GtkListStore *store = GTK_LIST_STORE( gtk_combo_box_get_model( GTK_COMBO_BOX( tpl_combo ) ) );
	GtkTreeIter   it;
	gint          i;

	gtk_list_store_clear( store );
	tpl_rows = 0;
	for( i = 0; i <= N_TEMPLATES; i++ )
	{
		if( i > 0 && i != extra_id && ! img_category_allows_mask( templates[i - 1].cats ) )
			continue;
		gtk_list_store_append( store, &it );
		gtk_list_store_set( store, &it, 0, img_template_name( i ), -1 );
		tpl_row_id[tpl_rows++] = i;
	}
}

static gint
tpl_row_of( gint id )
{
	gint r;
	for( r = 0; r < tpl_rows; r++ )
		if( tpl_row_id[r] == id )
			return( r );
	return( 0 );
}

static void
tpl_redraw( img_window_struct *img )
{
	img_taint_project( img );
	gtk_widget_queue_draw( img->image_area );
}

/* The mouse wheel over the list would change the template by accident while
 * scrolling the side panel. */
static gboolean
tpl_swallow_scroll( GtkEventControllerScroll *c, gdouble dx, gdouble dy, gpointer d )
{
	(void)c; (void)dx; (void)dy; (void)d;
	return( TRUE );
}

static void
tpl_combo_changed( GtkComboBox *combo, img_window_struct *img )
{
	gint row = gtk_combo_box_get_active( combo );
	gint id, sel = img_layer_selected();
	slide_struct *t = img_template_target( img );

	if( tpl_updating || row < 0 || row >= tpl_rows )
		return;
	id = tpl_row_id[row];
	if( t )
	{
		if( id == 0 )
		{
			/* "None": the title is taken off the timeline */
			img_layer_remove( img, sel );
			img_timeline_refresh();
			tpl_redraw( img );
			return;
		}
		t->tpl_id = id;
		img_template_apply_defaults( t );
	}
	else if( id > 0 && img->current_slide )
	{
		/* a new title over this slide (from the marked time, if it is on the slide) */
		gdouble a = img_slide_start_time( img, img->current_slide );
		gdouble st = a + ( img->current_slide->render ? img->current_slide->speed : 0 );
		gdouble b = st + img->current_slide->duration, cur = img_timeline_cursor(), start;

		start = ( cur >= st && cur < b - 0.5 ) ? cur : st;
		img_layer_select( NULL, img_layer_add( img, id, start, MAX( 3.0, b - start ), 0 ) );
	}
	img_template_ui_update( img );
	img_timeline_refresh();
	tpl_redraw( img );
}

static void
tpl_entry_changed( GtkEditable *editable, img_window_struct *img )
{
	gchar     **dst = NULL;
	gint        i;
	slide_struct *s = img_template_target( img );

	if( tpl_updating || ! s )
		return;
	for( i = 0; i < 4; i++ )
		if( GTK_WIDGET( editable ) == tpl_entry[i] )
			dst = i == 0 ? &s->tpl_headline : i == 1 ? &s->tpl_caption :
				  i == 2 ? &s->tpl_brand : &s->tpl_credit;
	if( ! dst )
		return;
	g_free( *dst );
	*dst = g_strdup( gtk_editable_get_text( editable ) );
	tpl_redraw( img );
}

static GtkWidget *tpl_anim_combo, *tpl_t0_spin, *tpl_dur_spin;
static GtkWidget *tpl_font_btn, *tpl_size_scale, *tpl_txt_btn, *tpl_effect_combo,
				 *tpl_drag_check, *tpl_reset_btn, *tpl_font_reset;

gboolean
img_template_drag_active( void )
{
	/* texts are now dragged directly in the preview (canvas.c) */
	return( FALSE );
}

static void
tpl_font_set( GtkFontButton *button, img_window_struct *img )
{
	PangoFontFamily *fam;

	if( tpl_updating || ! img_template_target( img ) )
		return;
	fam = gtk_font_chooser_get_font_family( GTK_FONT_CHOOSER( button ) );
	if( ! fam )
		return;
	g_free( img_template_target( img )->tpl_font );
	img_template_target( img )->tpl_font = g_strdup( pango_font_family_get_name( fam ) );
	tpl_redraw( img );
}

static void
tpl_font_default( GtkButton *button, img_window_struct *img )
{
	(void)button;
	if( ! img_template_target( img ) )
		return;
	g_free( img_template_target( img )->tpl_font );
	img_template_target( img )->tpl_font = NULL;
	img_template_ui_update( img );
	tpl_redraw( img );
}

static void
tpl_size_changed( GtkRange *range, img_window_struct *img )
{
	if( tpl_updating || ! img_template_target( img ) )
		return;
	img_template_target( img )->tpl_scale = gtk_range_get_value( range ) / 100.0;
	tpl_redraw( img );
}

static void
tpl_txt_color_set( GtkColorButton *button, img_window_struct *img )
{
	GdkColor col;

	if( tpl_updating || ! img_template_target( img ) )
		return;
	gtk_color_button_get_color( button, &col );
	img_template_target( img )->tpl_txt[0] = col.red   / 65535.0;
	img_template_target( img )->tpl_txt[1] = col.green / 65535.0;
	img_template_target( img )->tpl_txt[2] = col.blue  / 65535.0;
	img_template_target( img )->tpl_txt_set = TRUE;
	tpl_redraw( img );
}

static void
tpl_effect_changed( GtkComboBox *combo, img_window_struct *img )
{
	if( tpl_updating || ! img_template_target( img ) )
		return;
	img_template_target( img )->tpl_effect = MAX( 0, gtk_combo_box_get_active( combo ) );
	tpl_redraw( img );
}

static void
tpl_anim_changed( GtkComboBox *combo, img_window_struct *img )
{
	if( tpl_updating || ! img_template_target( img ) )
		return;
	img_template_target( img )->tpl_anim = MAX( 0, gtk_combo_box_get_active( combo ) );
	tpl_redraw( img );
}

static void
tpl_timing_changed( GtkSpinButton *spin, img_window_struct *img )
{
	ImgLayer *l = img_layer_nth( img_layer_selected() );
	(void)spin;
	if( tpl_updating || ! l )
		return;
	l->start = MAX( 0, gtk_spin_button_get_value( GTK_SPIN_BUTTON( tpl_t0_spin ) ) );
	l->dur = MAX( 0.2, gtk_spin_button_get_value( GTK_SPIN_BUTTON( tpl_dur_spin ) ) );
	img_layer_fit_lane( img_layer_selected() );
	img_taint_project( img );
	img_timeline_refresh();
	tpl_redraw( img );
}

/* Start and length of the selected title, after a change on the timeline */
void
img_template_timing_refresh( img_window_struct *img )
{
	ImgLayer *l = img_layer_nth( img_layer_selected() );
	(void)img;
	if( ! tpl_t0_spin || ! l )
		return;
	tpl_updating = TRUE;
	gtk_spin_button_set_value( GTK_SPIN_BUTTON( tpl_t0_spin ), l->start );
	gtk_spin_button_set_value( GTK_SPIN_BUTTON( tpl_dur_spin ), l->dur );
	tpl_updating = FALSE;
}

static void
tpl_reset_position( GtkButton *button, img_window_struct *img )
{
	(void)button;
	if( ! img_template_target( img ) )
		return;
	img_template_target( img )->tpl_dx = img_template_target( img )->tpl_dy = 0;
	tpl_redraw( img );
}

static void
tpl_color_set( GtkColorButton *button, img_window_struct *img )
{
	GdkColor col;

	if( tpl_updating || ! img_template_target( img ) )
		return;
	gtk_color_button_get_color( button, &col );
	img_template_target( img )->tpl_color[0] = col.red   / 65535.0;
	img_template_target( img )->tpl_color[1] = col.green / 65535.0;
	img_template_target( img )->tpl_color[2] = col.blue  / 65535.0;
	img_template_target( img )->tpl_color_set = TRUE;
	tpl_redraw( img );
}

void
img_template_ui_update( img_window_struct *img )
{
	slide_struct *s = img_template_target( img );
	ImgLayer     *lay = img_layer_nth( img_layer_selected() );
	gboolean      on = s && s->tpl_id > 0;
	gchar       **src[4];
	gint          i;

	if( ! tpl_combo )
		return;
	tpl_updating = TRUE;
	gtk_widget_set_sensitive( tpl_box, s != NULL || img->current_slide != NULL );
	if( ! s )
	{
		/* no title selected: the list adds one over the current slide */
		tpl_fill_combo( 0 );
		gtk_combo_box_set_active( GTK_COMBO_BOX( tpl_combo ), 0 );
		for( i = 0; i < 4; i++ )
		{
			gtk_editable_set_text( GTK_EDITABLE( tpl_entry[i] ), "" );
			gtk_widget_set_sensitive( tpl_entry[i], FALSE );
		}
		gtk_widget_set_sensitive( tpl_color_btn, FALSE );
		gtk_widget_set_sensitive( tpl_font_btn, FALSE );
		gtk_widget_set_sensitive( tpl_font_reset, FALSE );
		gtk_widget_set_sensitive( tpl_size_scale, FALSE );
		gtk_widget_set_sensitive( tpl_txt_btn, FALSE );
		gtk_widget_set_sensitive( tpl_effect_combo, FALSE );
		gtk_widget_set_sensitive( tpl_anim_combo, FALSE );
		gtk_widget_set_sensitive( tpl_t0_spin, FALSE );
		gtk_widget_set_sensitive( tpl_dur_spin, FALSE );
		gtk_widget_set_sensitive( tpl_drag_check, FALSE );
		gtk_widget_set_sensitive( tpl_reset_btn, FALSE );
		gtk_check_button_set_active( GTK_CHECK_BUTTON( tpl_drag_check ), FALSE );
	}
	tpl_fill_combo( s ? s->tpl_id : 0 );
	gtk_combo_box_set_active( GTK_COMBO_BOX( tpl_combo ), tpl_row_of( s ? s->tpl_id : 0 ) );
	img_festive_ui_update( img );
	if( s )
	{
		src[0] = &s->tpl_headline; src[1] = &s->tpl_caption;
		src[2] = &s->tpl_brand;    src[3] = &s->tpl_credit;
		for( i = 0; i < 4; i++ )
		{
			gtk_editable_set_text( GTK_EDITABLE( tpl_entry[i] ), *src[i] ? *src[i] : "" );
			gtk_widget_set_sensitive( tpl_entry[i], on );
		}
		gtk_widget_set_sensitive( tpl_color_btn, on );
		gtk_widget_set_sensitive( tpl_font_btn, on );
		gtk_widget_set_sensitive( tpl_font_reset, on );
		gtk_widget_set_sensitive( tpl_size_scale, on );
		gtk_widget_set_sensitive( tpl_txt_btn, on );
		gtk_widget_set_sensitive( tpl_effect_combo, on );
		gtk_widget_set_sensitive( tpl_anim_combo, on );
		gtk_combo_box_set_active( GTK_COMBO_BOX( tpl_anim_combo ), CLAMP( s->tpl_anim, 0, 4 ) );
		gtk_widget_set_sensitive( tpl_t0_spin, on );
		gtk_widget_set_sensitive( tpl_dur_spin, on );
		if( lay )
		{
			gtk_spin_button_set_value( GTK_SPIN_BUTTON( tpl_t0_spin ), lay->start );
			gtk_spin_button_set_value( GTK_SPIN_BUTTON( tpl_dur_spin ), lay->dur );
		}
		gtk_widget_set_sensitive( tpl_drag_check, on );
		gtk_widget_set_sensitive( tpl_reset_btn, on );
		if( ! on )
			gtk_check_button_set_active( GTK_CHECK_BUTTON( tpl_drag_check ), FALSE );
		if( s->tpl_font && *s->tpl_font )
			gtk_font_chooser_set_font( GTK_FONT_CHOOSER( tpl_font_btn ), s->tpl_font );
		else
			gtk_font_chooser_set_font( GTK_FONT_CHOOSER( tpl_font_btn ), "Sans 12" );
		gtk_range_set_value( GTK_RANGE( tpl_size_scale ), ( s->tpl_scale > 0 ? s->tpl_scale : 1.0 ) * 100 );
		gtk_combo_box_set_active( GTK_COMBO_BOX( tpl_effect_combo ), CLAMP( s->tpl_effect, 0, 4 ) );
		{
			GdkColor tc;
			gdouble  d0 = s->tpl_txt_set ? s->tpl_txt[0] : 1, d1 = s->tpl_txt_set ? s->tpl_txt[1] : 1,
					 d2 = s->tpl_txt_set ? s->tpl_txt[2] : 1;
			tc.red = d0 * 65535; tc.green = d1 * 65535; tc.blue = d2 * 65535;
			gtk_color_button_set_color( GTK_COLOR_BUTTON( tpl_txt_btn ), &tc );
		}
		if( s->tpl_color_set )
		{
			GdkColor col;
			col.red = s->tpl_color[0] * 65535; col.green = s->tpl_color[1] * 65535;
			col.blue = s->tpl_color[2] * 65535;
			gtk_color_button_set_color( GTK_COLOR_BUTTON( tpl_color_btn ), &col );
		}
	}
	tpl_updating = FALSE;
	img_video_ui_update( img );
	img_blur_ui_update( img );
}

GtkWidget *
img_template_panel_new( img_window_struct *img )
{
	GtkWidget *vbox = gtk_box_new( GTK_ORIENTATION_VERTICAL, 4 );
	GtkWidget *row, *label;
	gint i;
	static const gchar *labels[4] = { N_("Headline:"), N_("Caption:"), N_("Brand:"), N_("Credit:") };

	tpl_box = vbox;
	tpl_combo = _gtk_combo_box_new_text( FALSE );
	tpl_fill_combo( 0 );
	gtk_combo_box_set_active( GTK_COMBO_BOX( tpl_combo ), 0 );
	g_signal_connect( tpl_combo, "changed", G_CALLBACK( tpl_combo_changed ), img );
	{
		GtkEventController *sc = gtk_event_controller_scroll_new( GTK_EVENT_CONTROLLER_SCROLL_VERTICAL );
		gtk_event_controller_set_propagation_phase( sc, GTK_PHASE_CAPTURE );
		g_signal_connect( sc, "scroll", G_CALLBACK( tpl_swallow_scroll ), NULL );
		gtk_widget_add_controller( tpl_combo, sc );
	}
	gtk_box_pack_start( GTK_BOX( vbox ), tpl_combo, FALSE, FALSE, 0 );

	for( i = 0; i < 4; i++ )
	{
		row = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 6 );
		label = gtk_label_new( _( labels[i] ) );
		gtk_label_set_xalign( GTK_LABEL( label ), 0 );
		gtk_widget_set_size_request( label, 70, -1 );
		gtk_box_pack_start( GTK_BOX( row ), label, FALSE, FALSE, 0 );
		tpl_entry[i] = gtk_entry_new();
		gtk_widget_set_hexpand( tpl_entry[i], TRUE );
		gtk_widget_set_sensitive( tpl_entry[i], FALSE );
		g_signal_connect( tpl_entry[i], "changed", G_CALLBACK( tpl_entry_changed ), img );
		gtk_box_pack_start( GTK_BOX( row ), tpl_entry[i], TRUE, TRUE, 0 );
		gtk_box_pack_start( GTK_BOX( vbox ), row, FALSE, FALSE, 0 );
	}

	row = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 6 );
	label = gtk_label_new( _("Accent color:") );
	gtk_label_set_xalign( GTK_LABEL( label ), 0 );
	gtk_widget_set_size_request( label, 70, -1 );
	gtk_box_pack_start( GTK_BOX( row ), label, TRUE, TRUE, 0 );
	tpl_color_btn = gtk_color_button_new();
	gtk_widget_set_sensitive( tpl_color_btn, FALSE );
	g_signal_connect( tpl_color_btn, "color-set", G_CALLBACK( tpl_color_set ), img );
	gtk_box_pack_start( GTK_BOX( row ), tpl_color_btn, FALSE, FALSE, 0 );
	gtk_box_pack_start( GTK_BOX( vbox ), row, FALSE, FALSE, 0 );

	/* Text color */
	row = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 6 );
	label = gtk_label_new( _("Text color:") );
	gtk_label_set_xalign( GTK_LABEL( label ), 0 );
	gtk_widget_set_size_request( label, 70, -1 );
	gtk_box_pack_start( GTK_BOX( row ), label, TRUE, TRUE, 0 );
	tpl_txt_btn = gtk_color_button_new();
	gtk_widget_set_sensitive( tpl_txt_btn, FALSE );
	g_signal_connect( tpl_txt_btn, "color-set", G_CALLBACK( tpl_txt_color_set ), img );
	gtk_box_pack_start( GTK_BOX( row ), tpl_txt_btn, FALSE, FALSE, 0 );
	gtk_box_pack_start( GTK_BOX( vbox ), row, FALSE, FALSE, 0 );

	/* Font */
	row = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 6 );
	label = gtk_label_new( _("Font:") );
	gtk_label_set_xalign( GTK_LABEL( label ), 0 );
	gtk_widget_set_size_request( label, 70, -1 );
	gtk_box_pack_start( GTK_BOX( row ), label, FALSE, FALSE, 0 );
	tpl_font_btn = gtk_font_button_new();
	gtk_font_chooser_set_level( GTK_FONT_CHOOSER( tpl_font_btn ), GTK_FONT_CHOOSER_LEVEL_FAMILY );
	gtk_widget_set_hexpand( tpl_font_btn, TRUE );
	gtk_widget_set_sensitive( tpl_font_btn, FALSE );
	g_signal_connect( tpl_font_btn, "font-set", G_CALLBACK( tpl_font_set ), img );
	gtk_box_pack_start( GTK_BOX( row ), tpl_font_btn, TRUE, TRUE, 0 );
	tpl_font_reset = gtk_button_new_with_label( _("Default") );
	gtk_widget_set_tooltip_text( tpl_font_reset, _("Back to the template's own fonts") );
	gtk_widget_set_sensitive( tpl_font_reset, FALSE );
	g_signal_connect( tpl_font_reset, "clicked", G_CALLBACK( tpl_font_default ), img );
	gtk_box_pack_start( GTK_BOX( row ), tpl_font_reset, FALSE, FALSE, 0 );
	gtk_box_pack_start( GTK_BOX( vbox ), row, FALSE, FALSE, 0 );

	/* Text size */
	row = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 6 );
	label = gtk_label_new( _("Size (%):") );
	gtk_label_set_xalign( GTK_LABEL( label ), 0 );
	gtk_widget_set_size_request( label, 70, -1 );
	gtk_box_pack_start( GTK_BOX( row ), label, FALSE, FALSE, 0 );
	tpl_size_scale = gtk_scale_new_with_range( GTK_ORIENTATION_HORIZONTAL, 50, 200, 5 );
	gtk_scale_set_digits( GTK_SCALE( tpl_size_scale ), 0 );
	gtk_scale_set_draw_value( GTK_SCALE( tpl_size_scale ), TRUE );
	gtk_range_set_value( GTK_RANGE( tpl_size_scale ), 100 );
	gtk_widget_set_hexpand( tpl_size_scale, TRUE );
	gtk_widget_set_sensitive( tpl_size_scale, FALSE );
	g_signal_connect( tpl_size_scale, "value-changed", G_CALLBACK( tpl_size_changed ), img );
	{
		GtkEventController *sc = gtk_event_controller_scroll_new( GTK_EVENT_CONTROLLER_SCROLL_VERTICAL );
		gtk_event_controller_set_propagation_phase( sc, GTK_PHASE_CAPTURE );
		g_signal_connect( sc, "scroll", G_CALLBACK( tpl_swallow_scroll ), NULL );
		gtk_widget_add_controller( tpl_size_scale, sc );
	}
	gtk_box_pack_start( GTK_BOX( row ), tpl_size_scale, TRUE, TRUE, 0 );
	gtk_box_pack_start( GTK_BOX( vbox ), row, FALSE, FALSE, 0 );

	/* Effect */
	row = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 6 );
	label = gtk_label_new( _("Effect:") );
	gtk_label_set_xalign( GTK_LABEL( label ), 0 );
	gtk_widget_set_size_request( label, 70, -1 );
	gtk_box_pack_start( GTK_BOX( row ), label, FALSE, FALSE, 0 );
	tpl_effect_combo = _gtk_combo_box_new_text( FALSE );
	{
		GtkListStore *es = GTK_LIST_STORE( gtk_combo_box_get_model( GTK_COMBO_BOX( tpl_effect_combo ) ) );
		GtkTreeIter   ei;
		const gchar  *names[5] = { N_("Template default"), N_("None"), N_("Shadow"), N_("Outline"), N_("Glow") };
		for( i = 0; i < 5; i++ )
		{
			gtk_list_store_append( es, &ei );
			gtk_list_store_set( es, &ei, 0, gettext( names[i] ), -1 );
		}
	}
	gtk_combo_box_set_active( GTK_COMBO_BOX( tpl_effect_combo ), 0 );
	gtk_widget_set_hexpand( tpl_effect_combo, TRUE );
	gtk_widget_set_sensitive( tpl_effect_combo, FALSE );
	g_signal_connect( tpl_effect_combo, "changed", G_CALLBACK( tpl_effect_changed ), img );
	{
		GtkEventController *sc = gtk_event_controller_scroll_new( GTK_EVENT_CONTROLLER_SCROLL_VERTICAL );
		gtk_event_controller_set_propagation_phase( sc, GTK_PHASE_CAPTURE );
		g_signal_connect( sc, "scroll", G_CALLBACK( tpl_swallow_scroll ), NULL );
		gtk_widget_add_controller( tpl_effect_combo, sc );
	}
	gtk_box_pack_start( GTK_BOX( row ), tpl_effect_combo, TRUE, TRUE, 0 );
	gtk_box_pack_start( GTK_BOX( vbox ), row, FALSE, FALSE, 0 );

	/* Animation */
	row = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 6 );
	label = gtk_label_new( _("Animation:") );
	gtk_label_set_xalign( GTK_LABEL( label ), 0 );
	gtk_widget_set_size_request( label, 70, -1 );
	gtk_box_pack_start( GTK_BOX( row ), label, FALSE, FALSE, 0 );
	tpl_anim_combo = _gtk_combo_box_new_text( FALSE );
	{
		GtkListStore *es = GTK_LIST_STORE( gtk_combo_box_get_model( GTK_COMBO_BOX( tpl_anim_combo ) ) );
		GtkTreeIter   ei;
		const gchar  *names[5] = { N_("Smooth (default)"), N_("Fade"), N_("Slide up"), N_("Zoom in"), N_("None") };
		for( i = 0; i < 5; i++ )
		{
			gtk_list_store_append( es, &ei );
			gtk_list_store_set( es, &ei, 0, gettext( names[i] ), -1 );
		}
	}
	gtk_combo_box_set_active( GTK_COMBO_BOX( tpl_anim_combo ), 0 );
	gtk_widget_set_hexpand( tpl_anim_combo, TRUE );
	gtk_widget_set_sensitive( tpl_anim_combo, FALSE );
	gtk_widget_set_tooltip_text( tpl_anim_combo, _("How the title comes in and leaves. Seen in the preview and in the exported video.") );
	g_signal_connect( tpl_anim_combo, "changed", G_CALLBACK( tpl_anim_changed ), img );
	{
		GtkEventController *sc = gtk_event_controller_scroll_new( GTK_EVENT_CONTROLLER_SCROLL_VERTICAL );
		gtk_event_controller_set_propagation_phase( sc, GTK_PHASE_CAPTURE );
		g_signal_connect( sc, "scroll", G_CALLBACK( tpl_swallow_scroll ), NULL );
		gtk_widget_add_controller( tpl_anim_combo, sc );
	}
	gtk_box_pack_start( GTK_BOX( row ), tpl_anim_combo, TRUE, TRUE, 0 );
	gtk_box_pack_start( GTK_BOX( vbox ), row, FALSE, FALSE, 0 );

	/* Timing */
	row = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 6 );
	label = gtk_label_new( _("Starts at (s):") );
	gtk_label_set_xalign( GTK_LABEL( label ), 0 );
	gtk_box_pack_start( GTK_BOX( row ), label, FALSE, FALSE, 0 );
	tpl_t0_spin = gtk_spin_button_new_with_range( 0, 36000, 0.1 );
	gtk_spin_button_set_digits( GTK_SPIN_BUTTON( tpl_t0_spin ), 1 );
	gtk_widget_set_sensitive( tpl_t0_spin, FALSE );
	gtk_widget_set_tooltip_text( tpl_t0_spin, _("Moment of the video when the title comes in. Also: drag it on the T1/T2 tracks of the timeline.") );
	g_signal_connect( tpl_t0_spin, "value-changed", G_CALLBACK( tpl_timing_changed ), img );
	gtk_box_pack_start( GTK_BOX( row ), tpl_t0_spin, FALSE, FALSE, 0 );
	label = gtk_label_new( _("Stays for (s):") );
	gtk_label_set_xalign( GTK_LABEL( label ), 0 );
	gtk_box_pack_start( GTK_BOX( row ), label, FALSE, FALSE, 0 );
	tpl_dur_spin = gtk_spin_button_new_with_range( 0.2, 36000, 0.1 );
	gtk_spin_button_set_digits( GTK_SPIN_BUTTON( tpl_dur_spin ), 1 );
	gtk_widget_set_sensitive( tpl_dur_spin, FALSE );
	gtk_widget_set_tooltip_text( tpl_dur_spin, _("How long the title stays on screen. Also: drag its edges on the timeline.") );
	g_signal_connect( tpl_dur_spin, "value-changed", G_CALLBACK( tpl_timing_changed ), img );
	gtk_box_pack_start( GTK_BOX( row ), tpl_dur_spin, FALSE, FALSE, 0 );
	gtk_box_pack_start( GTK_BOX( vbox ), row, FALSE, FALSE, 0 );

	/* Position: drag the text in the preview */
	tpl_drag_check = gtk_check_button_new_with_label( _("Move the text by dragging in the preview") );
	gtk_widget_set_tooltip_text( tpl_drag_check, _("While this is on, dragging the preview moves the template text instead of the picture.") );
	gtk_widget_set_sensitive( tpl_drag_check, FALSE );
	gtk_widget_set_visible( tpl_drag_check, FALSE );     /* kept for the code; dragging needs no switch now */
	gtk_box_pack_start( GTK_BOX( vbox ), tpl_drag_check, FALSE, FALSE, 0 );
	{
		GtkWidget *hint = gtk_label_new( _("Drag the text in the preview to move it, pull a corner to change its size. Shift turns off snapping; arrow keys nudge it.") );
		gtk_label_set_wrap( GTK_LABEL( hint ), TRUE );
		gtk_label_set_xalign( GTK_LABEL( hint ), 0 );
		gtk_widget_add_css_class( hint, "dim-label" );
		gtk_box_pack_start( GTK_BOX( vbox ), hint, FALSE, FALSE, 0 );
	}
	tpl_reset_btn = gtk_button_new_with_label( _("Reset text position") );
	gtk_widget_set_sensitive( tpl_reset_btn, FALSE );
	g_signal_connect( tpl_reset_btn, "clicked", G_CALLBACK( tpl_reset_position ), img );
	gtk_box_pack_start( GTK_BOX( vbox ), tpl_reset_btn, FALSE, FALSE, 0 );

	gtk_widget_set_sensitive( vbox, FALSE );
	return( vbox );
}
