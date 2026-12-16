/*
 *  Copyright (c) 2026 Photeko contributors
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 */

/* Effect packs: install and remove extra transition families.
 *
 * A pack is a .zip (or .tar.gz / .tar.xz) holding, at its top or in one
 * folder:
 *
 *   pack.ini            [pack] name, id, version, author, description,
 *                              api (=1), ids (a range such as 1000-1009)
 *                       [build] sources (C files, relative), plugin (a .so)
 *   src/ (C files)      the plugin's source, compiled here with cc
 *   lib/ (a .so file)   or the plugin already compiled
 *   pixmaps/photeko-<n>.png / .gif   pictures for the picker (made here
 *                                    when they are missing)
 *
 * Installed: ~/.photeko/plugins/<id>.so, ~/.photeko/pixmaps/photeko-<n>.*,
 * and ~/.photeko/packs/<id>/pack.ini, which also records what was copied. */

#include <string.h>
#include <math.h>
#include <glib/gstdio.h>
#include <gmodule.h>
#include "effectpacks.h"
#include "support.h"
#include "callbacks.h"
#include "transition-picker.h"
#include "gtk4-compat.h"

typedef void (*RenderFunc)( cairo_t *, cairo_surface_t *, cairo_surface_t *, gdouble );

typedef struct
{
	gchar *name;   /* shown */
	gchar *func;
	gint   id;
} PackTrans;

/* ---- small helpers -------------------------------------------------------- */

static gchar *
home_path( const gchar *sub, const gchar *name )
{
	return( g_build_filename( g_get_home_dir(), ".photeko", sub, name, NULL ) );
}

static void
rm_rf( const gchar *path )
{
	if( g_file_test( path, G_FILE_TEST_IS_DIR ) && ! g_file_test( path, G_FILE_TEST_IS_SYMLINK ) )
	{
		GDir *d = g_dir_open( path, 0, NULL );
		const gchar *n;

		while( d && ( n = g_dir_read_name( d ) ) )
		{
			gchar *p = g_build_filename( path, n, NULL );
			rm_rf( p );
			g_free( p );
		}
		if( d )
			g_dir_close( d );
		g_rmdir( path );
	}
	else
		g_remove( path );
}

/* Runs @argv (no shell). TRUE when it exits with 0. */
static gboolean
run( gchar **argv, const gchar *cwd, gchar **out, gchar **err )
{
	gint     status = -1;
	gboolean ok;

	ok = g_spawn_sync( cwd, argv, NULL, G_SPAWN_SEARCH_PATH, NULL, NULL,
					   out, err, &status, NULL );
	return( ok && g_spawn_check_wait_status( status, NULL ) );
}

static gboolean
copy_file( const gchar *from, const gchar *to )
{
	gchar  *data = NULL, *tmp;
	gsize   len = 0;
	gboolean ok;

	if( ! g_file_get_contents( from, &data, &len, NULL ) )
		return( FALSE );
	/* a new file then a rename: a plugin that Photeko has loaded must not be
	 * overwritten in place */
	tmp = g_strconcat( to, ".new", NULL );
	ok = g_file_set_contents( tmp, data, len, NULL ) && g_rename( tmp, to ) == 0;
	if( ! ok )
		g_remove( tmp );
	g_free( tmp );
	g_free( data );
	return( ok );
}

/* A path inside the pack: relative, with no ".." */
static gboolean
safe_rel( const gchar *rel )
{
	gchar **parts;
	gboolean ok = TRUE;
	gint i;

	if( ! rel || ! *rel || g_path_is_absolute( rel ) )
		return( FALSE );
	parts = g_strsplit_set( rel, "/\\", -1 );
	for( i = 0; parts[i]; i++ )
		if( ! strcmp( parts[i], ".." ) )
			ok = FALSE;
	g_strfreev( parts );
	return( ok );
}

static gboolean
valid_pack_id( const gchar *id )
{
	const gchar *c;

	if( ! id || ! *id || strlen( id ) > 64 )
		return( FALSE );
	for( c = id; *c; c++ )
		if( ! g_ascii_isalnum( *c ) && *c != '-' && *c != '_' && *c != '.' )
			return( FALSE );
	return( *id != '.' );
}

static gboolean
parse_range( const gchar *s, gint *a, gint *b )
{
	gchar *end;

	if( ! s )
		return( FALSE );
	*a = (gint)g_ascii_strtoll( s, &end, 10 );
	while( *end == ' ' )
		end++;
	if( *end != '-' )
		return( FALSE );
	*b = (gint)g_ascii_strtoll( end + 1, NULL, 10 );
	return( *a > 0 && *b >= *a );
}

/* The machine that a .so is built for must be ours */
static gboolean
elf_matches( const gchar *so, gchar **why )
{
	guchar a[20], b[20];
	FILE  *f;
	gsize  na = 0, nb = 0;

	if( ( f = g_fopen( so, "rb" ) ) )
	{
		na = fread( a, 1, sizeof a, f );
		fclose( f );
	}
	if( ( f = g_fopen( "/proc/self/exe", "rb" ) ) )
	{
		nb = fread( b, 1, sizeof b, f );
		fclose( f );
	}
	if( na < 20 || memcmp( a, "\177ELF", 4 ) )
	{
		*why = g_strdup( _("the plugin is not a Linux library (.so)") );
		return( FALSE );
	}
	if( nb < 20 )
		return( TRUE );    /* cannot tell: let loading decide */
	if( a[4] != b[4] || a[5] != b[5] || a[18] != b[18] || a[19] != b[19] )
	{
		*why = g_strdup( _("the plugin was compiled for another kind of computer (32/64 bits or another processor)") );
		return( FALSE );
	}
	return( TRUE );
}

/* pack.ini (or pacote.ini) at the top of @dir, or in a folder one or two
 * levels down (zips often hold one top folder) */
static gchar *
find_manifest( const gchar *dir, gint depth )
{
	const gchar *names[] = { "pack.ini", "pacote.ini", NULL };
	GDir  *d;
	const gchar *n;
	gchar *found = NULL;
	gint   i;

	for( i = 0; names[i]; i++ )
	{
		gchar *p = g_build_filename( dir, names[i], NULL );
		if( g_file_test( p, G_FILE_TEST_IS_REGULAR ) )
			return( p );
		g_free( p );
	}
	if( depth <= 0 || ! ( d = g_dir_open( dir, 0, NULL ) ) )
		return( NULL );
	while( ! found && ( n = g_dir_read_name( d ) ) )
	{
		gchar *p = g_build_filename( dir, n, NULL );
		if( g_file_test( p, G_FILE_TEST_IS_DIR ) && ! g_file_test( p, G_FILE_TEST_IS_SYMLINK ) && n[0] != '_' )
			found = find_manifest( p, depth - 1 );
		g_free( p );
	}
	g_dir_close( d );
	return( found );
}

/* Files in @dir/@sub ending with @suffix, as paths relative to @dir */
static GPtrArray *
list_rel( const gchar *dir, const gchar *sub, const gchar *suffix )
{
	GPtrArray *a = g_ptr_array_new_with_free_func( g_free );
	gchar *d = sub ? g_build_filename( dir, sub, NULL ) : g_strdup( dir );
	GDir  *gd = g_dir_open( d, 0, NULL );
	const gchar *n;

	while( gd && ( n = g_dir_read_name( gd ) ) )
		if( g_str_has_suffix( n, suffix ) )
			g_ptr_array_add( a, sub ? g_build_filename( sub, n, NULL ) : g_strdup( n ) );
	if( gd )
		g_dir_close( gd );
	g_free( d );
	return( a );
}

static gboolean
extract( const gchar *file, const gchar *to, gchar **error )
{
	gchar *low = g_ascii_strdown( file, -1 ), *err = NULL;
	gboolean ok = FALSE, tried = FALSE;

	if( g_str_has_suffix( low, ".zip" ) )
	{
		if( g_find_program_in_path( "unzip" ) )
		{
			gchar *argv[] = { "unzip", "-q", "-o", (gchar *)file, "-d", (gchar *)to, NULL };
			tried = TRUE;
			ok = run( argv, NULL, NULL, &err );
		}
		if( ! ok && g_find_program_in_path( "bsdtar" ) )
		{
			gchar *argv[] = { "bsdtar", "-xf", (gchar *)file, "-C", (gchar *)to, NULL };
			tried = TRUE;
			g_free( err );
			ok = run( argv, NULL, NULL, &err );
		}
		if( ! ok && g_find_program_in_path( "python3" ) )
		{
			gchar *argv[] = { "python3", "-m", "zipfile", "-e", (gchar *)file, (gchar *)to, NULL };
			tried = TRUE;
			g_free( err );
			ok = run( argv, NULL, NULL, &err );
		}
		if( ! tried )
			*error = g_strdup( _("Cannot open .zip files: install the \"unzip\" program.") );
	}
	else if( g_str_has_suffix( low, ".tar.gz" ) || g_str_has_suffix( low, ".tgz" ) ||
			 g_str_has_suffix( low, ".tar.xz" ) || g_str_has_suffix( low, ".tar.bz2" ) ||
			 g_str_has_suffix( low, ".tar" ) )
	{
		gchar *argv[] = { "tar", "-xf", (gchar *)file, "-C", (gchar *)to, "--no-same-owner", NULL };
		tried = TRUE;
		ok = run( argv, NULL, NULL, &err );
	}
	else
		*error = g_strdup( _("An effect pack is a .zip (or .tar.gz) file.") );
	if( tried && ! ok )
		*error = g_strdup_printf( _("Cannot open the pack: %s"), err && *err ? err : _("the file is damaged") );
	g_free( err );
	g_free( low );
	return( ok );
}

/* ---- installed packs ------------------------------------------------------ */

typedef struct
{
	gchar *id, *name, *version, *author, *description, *kind, *group, *plugin;
	gint   first, last, count;
	gchar **files;
} Pack;

static void
pack_free( Pack *p )
{
	if( ! p )
		return;
	g_free( p->id ); g_free( p->name ); g_free( p->version ); g_free( p->author );
	g_free( p->description ); g_free( p->kind ); g_free( p->group ); g_free( p->plugin );
	g_strfreev( p->files );
	g_free( p );
}

static Pack *
pack_read( const gchar *ini )
{
	GKeyFile *kf = g_key_file_new();
	Pack     *p = NULL;

	if( g_key_file_load_from_file( kf, ini, G_KEY_FILE_NONE, NULL ) )
	{
		gchar *r = g_key_file_get_string( kf, "pack", "ids", NULL );
		p = g_new0( Pack, 1 );
		p->id = g_key_file_get_string( kf, "pack", "id", NULL );
		p->name = g_key_file_get_locale_string( kf, "pack", "name", NULL, NULL );
		p->version = g_key_file_get_string( kf, "pack", "version", NULL );
		p->author = g_key_file_get_string( kf, "pack", "author", NULL );
		p->description = g_key_file_get_locale_string( kf, "pack", "description", NULL, NULL );
		p->kind = g_key_file_get_string( kf, "installed", "kind", NULL );
		p->group = g_key_file_get_string( kf, "installed", "group", NULL );
		p->plugin = g_key_file_get_string( kf, "installed", "plugin", NULL );
		p->count = g_key_file_get_integer( kf, "installed", "count", NULL );
		p->files = g_key_file_get_string_list( kf, "installed", "files", NULL, NULL );
		if( ! parse_range( r, &p->first, &p->last ) )
			p->first = p->last = -1;
		g_free( r );
	}
	g_key_file_free( kf );
	return( p );
}

/* Every installed pack (list of Pack *) */
static GList *
packs_installed( void )
{
	gchar *root = home_path( "packs", NULL );
	GDir  *d = g_dir_open( root, 0, NULL );
	const gchar *n;
	GList *l = NULL;

	while( d && ( n = g_dir_read_name( d ) ) )
	{
		gchar *ini = g_build_filename( root, n, "pack.ini", NULL );
		Pack  *p = pack_read( ini );
		if( p && p->id )
			l = g_list_append( l, p );
		else
			pack_free( p );
		g_free( ini );
	}
	if( d )
		g_dir_close( d );
	g_free( root );
	return( l );
}

gchar *
img_effect_pack_for_id( gint id )
{
	GList *l, *all = packs_installed();
	gchar *name = NULL;

	for( l = all; l && ! name; l = l->next )
	{
		Pack *p = l->data;
		if( id >= p->first && id <= p->last )
			name = g_strdup( p->name ? p->name : p->id );
	}
	g_list_free_full( all, (GDestroyNotify)pack_free );
	return( name );
}

/* Families (top-level names) and ids in the transition list */
static gboolean
family_loaded( img_window_struct *img, const gchar *name )
{
	GtkTreeModel *m = gtk_combo_box_get_model( GTK_COMBO_BOX( img->transition_type ) );
	GtkTreeIter   it;
	gboolean      ok, found = FALSE;

	for( ok = gtk_tree_model_get_iter_first( m, &it ); ok && ! found; ok = gtk_tree_model_iter_next( m, &it ) )
	{
		gchar *n = NULL;
		gtk_tree_model_get( m, &it, 1, &n, -1 );
		found = gtk_tree_model_iter_has_child( m, &it ) && ! g_strcmp0( n, name );
		g_free( n );
	}
	return( found );
}

static gboolean
id_loaded( img_window_struct *img, gint id )
{
	GtkTreeModel *m = gtk_combo_box_get_model( GTK_COMBO_BOX( img->transition_type ) );
	GtkTreeIter   it, c;
	gboolean      ok, cok, found = FALSE;

	for( ok = gtk_tree_model_get_iter_first( m, &it ); ok && ! found; ok = gtk_tree_model_iter_next( m, &it ) )
		for( cok = gtk_tree_model_iter_children( m, &c, &it ); cok && ! found; cok = gtk_tree_model_iter_next( m, &c ) )
		{
			gint cid = -1;
			gtk_tree_model_get( m, &c, 3, &cid, -1 );
			found = cid == id;
		}
	return( found );
}

/* ---- pictures for the picker ---------------------------------------------- */

/* The two pictures of every thumbnail in the list: an orange "A" that
 * leaves and a blue "B" that arrives, as in Photeko's own families */
static cairo_surface_t *
sample( gboolean second, gint w, gint h )
{
	cairo_surface_t *s = cairo_image_surface_create( CAIRO_FORMAT_RGB24, w, h );
	cairo_t *cr = cairo_create( s );
	cairo_pattern_t *g = cairo_pattern_create_linear( 0, 0, 0, h );
	cairo_text_extents_t ext;
	const gchar *letter = second ? "B" : "A";

	if( ! second )
	{
		cairo_pattern_add_color_stop_rgb( g, 0, 0.95, 0.59, 0.11 );
		cairo_pattern_add_color_stop_rgb( g, 1, 0.84, 0.50, 0.09 );
	}
	else
	{
		cairo_pattern_add_color_stop_rgb( g, 0, 0.12, 0.62, 0.89 );
		cairo_pattern_add_color_stop_rgb( g, 1, 0.08, 0.52, 0.80 );
	}
	cairo_set_source( cr, g );
	cairo_paint( cr );
	cairo_select_font_face( cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD );
	cairo_set_font_size( cr, h * 0.72 );
	cairo_text_extents( cr, letter, &ext );
	cairo_move_to( cr, ( w - ext.width ) / 2 - ext.x_bearing, ( h - ext.height ) / 2 - ext.y_bearing );
	cairo_set_source_rgb( cr, 0.05, 0.05, 0.05 );
	cairo_show_text( cr, letter );
	cairo_pattern_destroy( g );
	cairo_destroy( cr );
	return( s );
}

/* One 27 x 18 frame of transition @f at @p */
static cairo_surface_t *
thumb_frame( RenderFunc f, cairo_surface_t *a, cairo_surface_t *b, gdouble p )
{
	gint W = cairo_image_surface_get_width( a ), H = cairo_image_surface_get_height( a );
	cairo_surface_t *big = cairo_image_surface_create( CAIRO_FORMAT_RGB24, W, H );
	cairo_surface_t *small = cairo_image_surface_create( CAIRO_FORMAT_RGB24, 27, 18 );
	cairo_t *cr = cairo_create( big );

	f( cr, a, b, p );
	cairo_destroy( cr );
	cr = cairo_create( small );
	cairo_scale( cr, 27.0 / W, 18.0 / H );
	cairo_set_source_surface( cr, big, 0, 0 );
	cairo_pattern_set_filter( cairo_get_source( cr ), CAIRO_FILTER_BEST );
	cairo_paint( cr );
	cairo_destroy( cr );
	cairo_surface_destroy( big );
	cairo_surface_flush( small );
	return( small );
}

/* A small GIF encoder: 6 x 7 x 6 colour cube, LZW, looping */
typedef struct
{
	GByteArray *out;
	guint32     acc;
	gint        nbits;
	guchar      blk[255];
	gint        blen;
} GifBits;

static void
gb_byte( GifBits *g, guchar c )
{
	g->blk[g->blen++] = c;
	if( g->blen == 255 )
	{
		guchar n = 255;
		g_byte_array_append( g->out, &n, 1 );
		g_byte_array_append( g->out, g->blk, 255 );
		g->blen = 0;
	}
}

static void
gb_code( GifBits *g, guint code, gint size )
{
	g->acc |= (guint32)code << g->nbits;
	g->nbits += size;
	while( g->nbits >= 8 )
	{
		gb_byte( g, g->acc & 0xff );
		g->acc >>= 8;
		g->nbits -= 8;
	}
}

static void
gif_lzw( GByteArray *out, const guchar *px, gint n )
{
	GifBits     g = { out, 0, 0, { 0 }, 0 };
	GHashTable *dict = g_hash_table_new( NULL, NULL );
	guint       clear = 256, eoi = 257, next = 258, prefix;
	gint        size = 9, i;
	guchar      min = 8, zero = 0;

	g_byte_array_append( out, &min, 1 );
	gb_code( &g, clear, size );
	prefix = px[0];
	for( i = 1; i < n; i++ )
	{
		guint    key = ( prefix << 8 ) | px[i];
		gpointer v = g_hash_table_lookup( dict, GUINT_TO_POINTER( key + 1 ) );

		if( v )
		{
			prefix = GPOINTER_TO_UINT( v ) - 1;
			continue;
		}
		gb_code( &g, prefix, size );
		if( next < 4096 )
		{
			if( next == ( 1u << size ) )
				size++;
			g_hash_table_insert( dict, GUINT_TO_POINTER( key + 1 ), GUINT_TO_POINTER( next + 1 ) );
			next++;
		}
		else
		{
			gb_code( &g, clear, size );
			g_hash_table_remove_all( dict );
			next = 258;
			size = 9;
		}
		prefix = px[i];
	}
	gb_code( &g, prefix, size );
	gb_code( &g, eoi, size );
	if( g.nbits > 0 )
		gb_byte( &g, g.acc & 0xff );
	if( g.blen )
	{
		guchar b = g.blen;
		g_byte_array_append( out, &b, 1 );
		g_byte_array_append( out, g.blk, g.blen );
	}
	g_byte_array_append( out, &zero, 1 );
	g_hash_table_destroy( dict );
}

static gboolean
write_gif( const gchar *path, cairo_surface_t **frames, gint nf, gint delay_cs )
{
	GByteArray *o = g_byte_array_new();
	gint w = 27, h = 18, i, f;
	guchar hdr[13] = { 'G','I','F','8','9','a', 27, 0, 18, 0, 0xF7, 0, 0 };
	guchar loop[19] = { 0x21, 0xFF, 0x0B, 'N','E','T','S','C','A','P','E','2','.','0', 0x03, 0x01, 0, 0, 0 };
	guchar *px = g_new( guchar, w * h );
	gboolean ok;

	g_byte_array_append( o, hdr, 13 );
	for( i = 0; i < 256; i++ )
	{
		guchar c[3] = { 0, 0, 0 };
		if( i < 252 )
		{
			c[0] = ( i / 42 ) * 51;
			c[1] = ( ( i / 6 ) % 7 ) * 255 / 6;
			c[2] = ( i % 6 ) * 51;
		}
		g_byte_array_append( o, c, 3 );
	}
	g_byte_array_append( o, loop, 19 );
	for( f = 0; f < nf; f++ )
	{
		guchar gce[8] = { 0x21, 0xF9, 0x04, 0x04, delay_cs & 0xff, delay_cs >> 8, 0, 0 };
		guchar desc[10] = { 0x2C, 0, 0, 0, 0, 27, 0, 18, 0, 0 };
		guchar *d = cairo_image_surface_get_data( frames[f] );
		gint stride = cairo_image_surface_get_stride( frames[f] ), x, y;

		for( y = 0; y < h; y++ )
			for( x = 0; x < w; x++ )
			{
				guint32 v = *(guint32 *)( d + y * stride + x * 4 );
				gint r = ( v >> 16 ) & 0xff, gg = ( v >> 8 ) & 0xff, b = v & 0xff;
				px[y * w + x] = (guchar)( ( ( r * 5 + 127 ) / 255 ) * 42 + ( ( gg * 6 + 127 ) / 255 ) * 6 + ( b * 5 + 127 ) / 255 );
			}
		g_byte_array_append( o, gce, 8 );
		g_byte_array_append( o, desc, 10 );
		gif_lzw( o, px, w * h );
	}
	{
		guchar end = 0x3B;
		g_byte_array_append( o, &end, 1 );
	}
	ok = g_file_set_contents( path, (gchar *)o->data, o->len, NULL );
	g_byte_array_free( o, TRUE );
	g_free( px );
	return( ok );
}

/* Makes photeko-<id>.png and .gif in @dir for the transitions that came without */
static void
make_pictures( GModule *m, GArray *trans, const gchar *pixdir, const gchar *outdir )
{
	cairo_surface_t *a = sample( FALSE, 270, 180 ), *b = sample( TRUE, 270, 180 );
	guint i;

	for( i = 0; i < trans->len; i++ )
	{
		PackTrans *t = &g_array_index( trans, PackTrans, i );
		gchar *png = g_strdup_printf( "%s/photeko-%d.png", outdir, t->id );
		gchar *gif = g_strdup_printf( "%s/photeko-%d.gif", outdir, t->id );
		gchar *src_png = g_strdup_printf( "%s/photeko-%d.png", pixdir, t->id );
		gchar *src_gif = g_strdup_printf( "%s/photeko-%d.gif", pixdir, t->id );
		RenderFunc f = NULL;

		if( g_file_test( src_png, G_FILE_TEST_IS_REGULAR ) )
			copy_file( src_png, png );
		if( g_file_test( src_gif, G_FILE_TEST_IS_REGULAR ) )
			copy_file( src_gif, gif );
		if( ( ! g_file_test( png, G_FILE_TEST_EXISTS ) || ! g_file_test( gif, G_FILE_TEST_EXISTS ) ) &&
			g_module_symbol( m, t->func, (gpointer *)&f ) && f )
		{
			if( ! g_file_test( png, G_FILE_TEST_EXISTS ) )
			{
				cairo_surface_t *s = thumb_frame( f, a, b, 0.5 );
				cairo_surface_write_to_png( s, png );
				cairo_surface_destroy( s );
			}
			if( ! g_file_test( gif, G_FILE_TEST_EXISTS ) )
			{
				cairo_surface_t *fr[30];
				gint k;
				for( k = 0; k < 30; k++ )
					fr[k] = thumb_frame( f, a, b, k / 29.0 );
				write_gif( gif, fr, 30, 6 );
				for( k = 0; k < 30; k++ )
					cairo_surface_destroy( fr[k] );
			}
		}
		g_free( png ); g_free( gif ); g_free( src_png ); g_free( src_gif );
	}
	cairo_surface_destroy( a );
	cairo_surface_destroy( b );
}

/* ---- compiling ------------------------------------------------------------ */

static gchar *
missing_tools( void )
{
	GString *s = g_string_new( NULL );
	gchar *cc = g_find_program_in_path( "cc" ), *gcc = g_find_program_in_path( "gcc" );
	gchar *pc = g_find_program_in_path( "pkg-config" );

	if( ! cc && ! gcc )
		g_string_append( s, _("a C compiler (gcc)\n") );
	if( ! pc )
		g_string_append( s, _("pkg-config\n") );
	else
	{
		gchar *a1[] = { "pkg-config", "--exists", "cairo", NULL };
		gchar *a2[] = { "pkg-config", "--exists", "glib-2.0", "gmodule-2.0", NULL };
		if( ! run( a1, NULL, NULL, NULL ) )
			g_string_append( s, _("the cairo development files\n") );
		if( ! run( a2, NULL, NULL, NULL ) )
			g_string_append( s, _("the GLib development files\n") );
	}
	g_free( cc ); g_free( gcc ); g_free( pc );
	if( s->len == 0 )
	{
		g_string_free( s, TRUE );
		return( NULL );
	}
	g_string_append( s, _("\nDebian, Ubuntu, Mint:  sudo apt install build-essential pkg-config libcairo2-dev libglib2.0-dev\n"
						  "Fedora:  sudo dnf install gcc pkgconf cairo-devel glib2-devel\n"
						  "Arch:  sudo pacman -S base-devel cairo glib2") );
	return( g_string_free( s, FALSE ) );
}

static gboolean
compile( const gchar *base, GPtrArray *sources, const gchar *out, gchar **log )
{
	gchar *flags = NULL, *e = NULL, *cc = g_find_program_in_path( "cc" );
	gchar **fl = NULL;
	gint   nfl = 0, i;
	GPtrArray *argv = g_ptr_array_new();
	gboolean ok = FALSE;
	gchar *pargv[] = { "pkg-config", "--cflags", "--libs", "cairo", "glib-2.0", "gmodule-2.0", NULL };
	gchar *inc = g_build_filename( base, "include", NULL );

	if( ! run( pargv, NULL, &flags, &e ) || ! g_shell_parse_argv( g_strstrip( flags ), &nfl, &fl, NULL ) )
	{
		*log = g_strdup_printf( "pkg-config: %s", e ? e : "" );
		goto done;
	}
	g_ptr_array_add( argv, cc ? cc : "gcc" );
	g_ptr_array_add( argv, "-shared" );
	g_ptr_array_add( argv, "-fPIC" );
	g_ptr_array_add( argv, "-O2" );
	g_ptr_array_add( argv, "-Wall" );
	g_ptr_array_add( argv, "-o" );
	g_ptr_array_add( argv, (gchar *)out );
	g_ptr_array_add( argv, "-I" );
	g_ptr_array_add( argv, inc );
	for( i = 0; i < (gint)sources->len; i++ )
		g_ptr_array_add( argv, g_ptr_array_index( sources, i ) );
	for( i = 0; i < nfl; i++ )
		g_ptr_array_add( argv, fl[i] );
	g_ptr_array_add( argv, "-lm" );
	g_ptr_array_add( argv, NULL );
	g_free( e );
	e = NULL;
	ok = run( (gchar **)argv->pdata, base, NULL, &e );
	*log = e;
	e = NULL;
done:
	g_free( e );
	g_free( flags );
	g_strfreev( fl );
	g_free( inc );
	g_free( cc );
	g_ptr_array_free( argv, TRUE );
	return( ok );
}

/* ---- install -------------------------------------------------------------- */

static gint
ask( GtkWindow *parent, const gchar *text, const gchar *ok_label )
{
	GtkWidget *d = gtk_message_dialog_new( parent, GTK_DIALOG_MODAL, GTK_MESSAGE_WARNING,
										   GTK_BUTTONS_NONE, "%s", text );
	gint r;

	gtk_dialog_add_button( GTK_DIALOG( d ), _("_Cancel"), GTK_RESPONSE_CANCEL );
	gtk_dialog_add_button( GTK_DIALOG( d ), ok_label, GTK_RESPONSE_OK );
	gtk_window_set_title( GTK_WINDOW( d ), _("Effect packs") );
	r = gtk_dialog_run( GTK_DIALOG( d ) );
	gtk_widget_destroy( d );
	return( r );
}

static GtkWindow *pack_window = NULL;

gboolean
img_effect_pack_install( img_window_struct *img, const gchar *file, gboolean interactive, gchar **error )
{
	gchar     *tmp = g_dir_make_tmp( "photeko-pack-XXXXXX", NULL );
	gchar     *ini = NULL, *base = NULL, *id = NULL, *name = NULL, *range = NULL, *version = NULL;
	gchar     *so = NULL, *log = NULL, *group = NULL, *why = NULL;
	GKeyFile  *kf = g_key_file_new();
	GArray    *trans = g_array_new( FALSE, TRUE, sizeof( PackTrans ) );
	GModule   *m = NULL;
	GList     *installed = NULL, *l;
	gint       first, last, api;
	gboolean   ok = FALSE, compiled_here = FALSE, update = FALSE;
	GtkWindow *parent = pack_window ? pack_window : GTK_WINDOW( img->photeko_window );
	guint      i;

	*error = NULL;
	if( ! tmp )
	{
		*error = g_strdup( _("Cannot make a temporary folder.") );
		goto out;
	}
	if( ! extract( file, tmp, error ) )
		goto out;
	if( ! ( ini = find_manifest( tmp, 2 ) ) )
	{
		*error = g_strdup( _("This file is not an effect pack: pack.ini is missing.") );
		goto out;
	}
	base = g_path_get_dirname( ini );
	if( ! g_key_file_load_from_file( kf, ini, G_KEY_FILE_KEEP_TRANSLATIONS, NULL ) )
	{
		*error = g_strdup( _("pack.ini cannot be read.") );
		goto out;
	}

	/* what the pack says about itself */
	name = g_key_file_get_locale_string( kf, "pack", "name", NULL, NULL );
	id = g_key_file_get_string( kf, "pack", "id", NULL );
	version = g_key_file_get_string( kf, "pack", "version", NULL );
	range = g_key_file_get_string( kf, "pack", "ids", NULL );
	api = g_key_file_has_key( kf, "pack", "api", NULL ) ? g_key_file_get_integer( kf, "pack", "api", NULL ) : 1;
	if( ! name || ! *name )
	{
		*error = g_strdup( _("pack.ini: the pack has no name.") );
		goto out;
	}
	if( ! valid_pack_id( id ) )
	{
		*error = g_strdup( _("pack.ini: \"id\" is missing or has characters other than letters, digits, - and _.") );
		goto out;
	}
	if( api > IMG_PACK_API )
	{
		*error = g_strdup_printf( _("This pack needs a newer Photeko (pack interface %d; this Photeko has %d)."), api, IMG_PACK_API );
		goto out;
	}
	if( ! parse_range( range, &first, &last ) || first < IMG_PACK_FIRST_ID || last - first > 999 )
	{
		*error = g_strdup_printf( _("pack.ini: \"ids\" must be a range of transition numbers from %d up, such as 1000-1009."), IMG_PACK_FIRST_ID );
		goto out;
	}

	/* the numbers must not clash with another pack */
	installed = packs_installed();
	for( l = installed; l; l = l->next )
	{
		Pack *p = l->data;
		if( ! g_strcmp0( p->id, id ) )
		{
			update = TRUE;
			continue;
		}
		if( p->first >= 0 && first <= p->last && last >= p->first )
		{
			*error = g_strdup_printf( _("The transition numbers of this pack (%d-%d) are already used by the pack \"%s\" (%d-%d). Remove that pack first, or ask the author for other numbers."),
									  first, last, p->name ? p->name : p->id, p->first, p->last );
			goto out;
		}
	}

	/* the plugin: compiled here from the source, or as it came */
	{
		gchar    **srcs = g_key_file_get_string_list( kf, "build", "sources", NULL, NULL );
		gchar     *plug = g_key_file_get_string( kf, "build", "plugin", NULL );
		GPtrArray *sources = g_ptr_array_new_with_free_func( g_free );
		gchar     *missing;

		if( srcs )
		{
			for( i = 0; srcs[i]; i++ )
			{
				gchar *s = g_strstrip( g_strdup( srcs[i] ) );
				if( ! safe_rel( s ) )
				{
					*error = g_strdup_printf( _("pack.ini: \"%s\" is not a file inside the pack."), s );
					g_free( s );
					break;
				}
				g_ptr_array_add( sources, s );
			}
		}
		else
		{
			GPtrArray *a = list_rel( base, "src", ".c" );
			for( i = 0; i < a->len; i++ )
				g_ptr_array_add( sources, g_strdup( g_ptr_array_index( a, i ) ) );
			g_ptr_array_free( a, TRUE );
		}
		if( ! plug )
		{
			GPtrArray *a = list_rel( base, "lib", ".so" );
			if( a->len == 0 )
			{
				g_ptr_array_free( a, TRUE );
				a = list_rel( base, NULL, ".so" );
			}
			if( a->len )
				plug = g_strdup( g_ptr_array_index( a, 0 ) );
			g_ptr_array_free( a, TRUE );
		}
		else if( ! safe_rel( plug ) )
		{
			g_free( plug );
			plug = NULL;
		}
		g_strfreev( srcs );
		if( *error )
		{
			g_ptr_array_free( sources, TRUE );
			g_free( plug );
			goto out;
		}

		/* listed source files that the zip does not have: a pack that ships
		 * only its compiled plugin may keep the [build] lines of its author */
		for( i = 0; i < sources->len; i++ )
		{
			gchar *f = g_build_filename( base, g_ptr_array_index( sources, i ), NULL );
			gboolean there = g_file_test( f, G_FILE_TEST_IS_REGULAR );
			g_free( f );
			if( ! there )
			{
				if( ! plug )
				{
					*error = g_strdup_printf( _("The source file %s is missing in the pack."), (gchar *)g_ptr_array_index( sources, i ) );
					g_ptr_array_free( sources, TRUE );
					goto out;
				}
				g_ptr_array_set_size( sources, 0 );
				break;
			}
		}

		missing = sources->len ? missing_tools() : NULL;
		if( sources->len && ! missing )
		{
			so = g_build_filename( tmp, "_built.so", NULL );
			img_message( img, FALSE, _("Compiling the effect pack \"%s\"...\n"), name );
			if( ! compile( base, sources, so, &log ) )
			{
				*error = g_strdup_printf( _("The pack could not be compiled:\n\n%s"), log && *log ? log : "?" );
				g_ptr_array_free( sources, TRUE );
				g_free( plug );
				goto out;
			}
			if( log && *log )
				img_message( img, FALSE, "%s\n", log );
			compiled_here = TRUE;
		}
		else if( plug )
		{
			so = g_build_filename( base, plug, NULL );
			if( ! elf_matches( so, &why ) )
			{
				*error = g_strdup_printf( _("This pack cannot be used here: %s.%s"), why,
										  sources->len ? _("\n\nIt also has its source, but compiling needs:\n") : "" );
				if( sources->len && missing )
				{
					gchar *t = g_strconcat( *error, missing, NULL );
					g_free( *error );
					*error = t;
				}
				g_free( missing );
				g_ptr_array_free( sources, TRUE );
				g_free( plug );
				goto out;
			}
			if( interactive )
			{
				gchar *msg = g_strdup_printf( _("\"%s\" comes already compiled.\n\nA compiled pack is a program: it runs with your permissions, like any program you install. Install it only if it comes from someone you trust.%s"),
											  name, missing && sources->len ? _("\n\n(It also has its source, but this computer cannot compile it.)") : "" );
				gint r = ask( parent, msg, _("_Install") );
				g_free( msg );
				if( r != GTK_RESPONSE_OK )
				{
					g_free( missing );
					g_ptr_array_free( sources, TRUE );
					g_free( plug );
					goto out;   /* cancelled: no error */
				}
			}
		}
		else if( sources->len )
		{
			*error = g_strdup_printf( _("This pack must be compiled, and this computer needs:\n\n%s"), missing );
			g_free( missing );
			g_ptr_array_free( sources, TRUE );
			g_free( plug );
			goto out;
		}
		else
		{
			*error = g_strdup( _("The pack has neither source (src/*.c) nor a compiled plugin (.so).") );
			g_ptr_array_free( sources, TRUE );
			g_free( plug );
			goto out;
		}
		g_free( missing );
		g_ptr_array_free( sources, TRUE );
		g_free( plug );
	}

	/* check what the plugin gives */
	{
		void (*info)( gchar **, gchar *** ) = NULL;
		gchar *g = NULL, **t = NULL, **bak;

		m = g_module_open( so, G_MODULE_BIND_LOCAL );
		if( ! m || ! g_module_symbol( m, "img_get_plugin_info", (gpointer *)&info ) || ! info )
		{
			*error = g_strdup_printf( _("The plugin cannot be loaded: %s"), m ? _("img_get_plugin_info() is missing") : g_module_error() );
			goto out;
		}
		info( &g, &t );
		group = g_strdup( g );
		if( ! group || ! *group )
		{
			*error = g_strdup( _("The plugin has no family name.") );
			g_free( t );
			goto out;
		}
		for( bak = t; t && *t; t += 3 )
		{
			PackTrans pt;
			gpointer  sym = NULL;
			guint     k;

			pt.name = g_strdup( t[0] );
			pt.func = g_strdup( t[1] );
			pt.id = GPOINTER_TO_INT( t[2] );
			g_array_append_val( trans, pt );
			if( pt.id < first || pt.id > last )
			{
				*error = g_strdup_printf( _("The transition \"%s\" has the number %d, outside the range of the pack (%d-%d)."), pt.name, pt.id, first, last );
				break;
			}
			if( ! g_module_symbol( m, pt.func, &sym ) || ! sym )
			{
				*error = g_strdup_printf( _("The function %s of \"%s\" is missing in the plugin."), pt.func, pt.name );
				break;
			}
			for( k = 0; k + 1 < trans->len; k++ )
				if( g_array_index( trans, PackTrans, k ).id == pt.id )
				{
					*error = g_strdup_printf( _("The number %d is used twice in the pack."), pt.id );
					break;
				}
			if( *error )
				break;
			if( ! update && id_loaded( img, pt.id ) )
			{
				*error = g_strdup_printf( _("The number %d is already used by a transition that Photeko has loaded."), pt.id );
				break;
			}
		}
		g_free( bak );
		if( *error )
			goto out;
		if( trans->len == 0 )
		{
			*error = g_strdup( _("The plugin gives no transitions.") );
			goto out;
		}
		if( ! update && family_loaded( img, group ) )
		{
			*error = g_strdup_printf( _("A family called \"%s\" already exists. The pack must use another name in img_get_plugin_info()."), group );
			goto out;
		}
	}

	/* install */
	{
		gchar   *plugdir = home_path( "plugins", NULL ), *pixdir = home_path( "pixmaps", NULL );
		gchar   *packdir = home_path( "packs", id ), *dest = NULL, *picdir;
		gchar   *srcpix = g_build_filename( base, "pixmaps", NULL );
		GPtrArray *files = g_ptr_array_new_with_free_func( g_free );
		GKeyFile *rec = g_key_file_new();
		gchar   *data, *recpath, *when;
		GDateTime *now = g_date_time_new_now_local();

		g_mkdir_with_parents( plugdir, 0755 );
		g_mkdir_with_parents( pixdir, 0755 );
		g_mkdir_with_parents( packdir, 0755 );
		picdir = g_build_filename( tmp, "_pictures", NULL );
		g_mkdir_with_parents( picdir, 0755 );
		make_pictures( m, trans, srcpix, picdir );

		dest = g_strdup_printf( "%s/%s.%s", plugdir, id, G_MODULE_SUFFIX );
		if( ! copy_file( so, dest ) )
		{
			*error = g_strdup_printf( _("Cannot write %s."), dest );
			g_free( dest ); g_free( plugdir ); g_free( pixdir ); g_free( packdir ); g_free( picdir ); g_free( srcpix );
			g_ptr_array_free( files, TRUE );
			g_key_file_free( rec );
			g_date_time_unref( now );
			goto out;
		}
		for( i = 0; i < trans->len; i++ )
		{
			const gchar *ext[] = { "png", "gif" };
			gint k;
			for( k = 0; k < 2; k++ )
			{
				gchar *n = g_strdup_printf( "photeko-%d.%s", g_array_index( trans, PackTrans, i ).id, ext[k] );
				gchar *from = g_build_filename( picdir, n, NULL ), *to = g_build_filename( pixdir, n, NULL );
				if( g_file_test( from, G_FILE_TEST_EXISTS ) && copy_file( from, to ) )
					g_ptr_array_add( files, g_strdup( to ) );
				g_free( n ); g_free( from ); g_free( to );
			}
		}

		/* the record: pack.ini as it came, plus what was installed */
		g_key_file_load_from_file( rec, ini, G_KEY_FILE_KEEP_COMMENTS | G_KEY_FILE_KEEP_TRANSLATIONS, NULL );
		when = g_date_time_format( now, "%Y-%m-%d %H:%M" );
		g_key_file_set_string( rec, "installed", "kind", compiled_here ? "source" : "compiled" );
		g_key_file_set_string( rec, "installed", "group", group );
		g_key_file_set_string( rec, "installed", "plugin", dest );
		g_key_file_set_integer( rec, "installed", "count", trans->len );
		g_key_file_set_string( rec, "installed", "date", when );
		g_key_file_set_string_list( rec, "installed", "files", (const gchar * const *)files->pdata, files->len );
		data = g_key_file_to_data( rec, NULL, NULL );
		recpath = g_build_filename( packdir, "pack.ini", NULL );
		g_file_set_contents( recpath, data, -1, NULL );
		/* keep the source, for reference and to build it again */
		{
			gchar *keep = g_build_filename( packdir, "src", NULL ), *from = g_build_filename( base, "src", NULL );
			GPtrArray *a = list_rel( base, "src", ".c" ), *hs = list_rel( base, "src", ".h" );
			guint k;
			if( a->len || hs->len )
				g_mkdir_with_parents( keep, 0755 );
			for( k = 0; k < a->len; k++ )
			{
				gchar *f = g_build_filename( base, g_ptr_array_index( a, k ), NULL ), *t = g_build_filename( packdir, g_ptr_array_index( a, k ), NULL );
				copy_file( f, t ); g_free( f ); g_free( t );
			}
			for( k = 0; k < hs->len; k++ )
			{
				gchar *f = g_build_filename( base, g_ptr_array_index( hs, k ), NULL ), *t = g_build_filename( packdir, g_ptr_array_index( hs, k ), NULL );
				copy_file( f, t ); g_free( f ); g_free( t );
			}
			g_ptr_array_free( a, TRUE ); g_ptr_array_free( hs, TRUE );
			g_free( keep ); g_free( from );
		}
		g_free( recpath ); g_free( data ); g_free( when );
		g_key_file_free( rec );
		g_date_time_unref( now );
		g_ptr_array_free( files, TRUE );
		g_free( srcpix ); g_free( picdir );

		/* into the list now, without restarting */
		if( update && family_loaded( img, group ) )
			img_message( img, FALSE, _("Effect pack \"%s\" updated. Restart Photeko to use the new version.\n"), name );
		else
		{
			gchar *e = NULL;
			if( img_load_plugin_file( img, dest, &e ) )
			{
				img_transition_picker_refresh();
				img_message( img, FALSE, _("Effect pack \"%s\" installed: %d transitions in the \"%s\" family.\n"), name, trans->len, group );
			}
			else
			{
				img_message( img, TRUE, _("Effect pack \"%s\" installed; it will appear after restarting Photeko (%s).\n"), name, e ? e : "" );
				g_free( e );
			}
		}
		g_free( dest ); g_free( plugdir ); g_free( pixdir ); g_free( packdir );
		ok = TRUE;
	}

out:
	if( m )
		g_module_close( m );
	for( i = 0; i < trans->len; i++ )
	{
		g_free( g_array_index( trans, PackTrans, i ).name );
		g_free( g_array_index( trans, PackTrans, i ).func );
	}
	g_array_free( trans, TRUE );
	g_list_free_full( installed, (GDestroyNotify)pack_free );
	if( tmp )
		rm_rf( tmp );
	g_free( tmp ); g_free( ini ); g_free( base ); g_free( id ); g_free( name ); g_free( range );
	g_free( version ); g_free( so ); g_free( log ); g_free( group ); g_free( why );
	g_key_file_free( kf );
	return( ok );
}

/* ---- remove --------------------------------------------------------------- */

static gint
slides_using( img_window_struct *img, gint first, gint last )
{
	GtkTreeModel *m = GTK_TREE_MODEL( img->thumbnail_model );
	GtkTreeIter it;
	gint n = 0;

	if( gtk_tree_model_get_iter_first( m, &it ) )
		do
		{
			slide_struct *s = NULL;
			gtk_tree_model_get( m, &it, 1, &s, -1 );
			if( s && s->transition_id >= first && s->transition_id <= last )
				n++;
		}
		while( gtk_tree_model_iter_next( m, &it ) );
	return( n );
}

static gboolean
pack_remove( img_window_struct *img, Pack *p )
{
	gchar *dir = home_path( "packs", p->id ), *msg;
	gint   used = slides_using( img, p->first, p->last ), i;

	if( used )
		msg = g_strdup_printf( _("Remove the effect pack \"%s\"?\n\n%d slide(s) of this video use its transitions. They keep working until Photeko is closed; when the project is opened again without the pack, those slides have no transition."), p->name, used );
	else
		msg = g_strdup_printf( _("Remove the effect pack \"%s\"?\n\nIts transitions leave the list when Photeko is restarted."), p->name );
	if( ask( pack_window, msg, _("_Remove") ) != GTK_RESPONSE_OK )
	{
		g_free( msg );
		g_free( dir );
		return( FALSE );
	}
	g_free( msg );
	if( p->plugin && g_str_has_prefix( p->plugin, g_get_home_dir() ) )
		g_remove( p->plugin );
	for( i = 0; p->files && p->files[i]; i++ )
		if( g_str_has_prefix( p->files[i], g_get_home_dir() ) )
			g_remove( p->files[i] );
	rm_rf( dir );
	g_free( dir );
	img_message( img, FALSE, _("Effect pack \"%s\" removed.\n"), p->name );
	return( TRUE );
}

/* ---- the window ------------------------------------------------------------ */

static GtkWidget *pack_list = NULL;

static void
fill_list( void )
{
	GtkWidget *c;
	GList *all = packs_installed(), *l;

	while( ( c = gtk_widget_get_first_child( pack_list ) ) )
		gtk_list_box_remove( GTK_LIST_BOX( pack_list ), c );
	for( l = all; l; l = l->next )
	{
		Pack *p = l->data;
		GtkWidget *row = gtk_list_box_row_new(), *box = gtk_box_new( GTK_ORIENTATION_VERTICAL, 2 );
		GtkWidget *t = gtk_label_new( NULL ), *info = gtk_label_new( NULL ), *desc;
		gchar *mk, *in;

		mk = g_markup_printf_escaped( "<b>%s</b>  %s%s%s", p->name ? p->name : p->id,
									  p->version ? p->version : "",
									  p->author ? " · " : "", p->author ? p->author : "" );
		gtk_label_set_markup( GTK_LABEL( t ), mk );
		g_free( mk );
		in = g_strdup_printf( _("%d transitions in \"%s\" · numbers %d-%d · %s"), p->count, p->group ? p->group : "?",
							  p->first, p->last,
							  ! g_strcmp0( p->kind, "source" ) ? _("compiled on this computer") : _("came compiled") );
		gtk_label_set_text( GTK_LABEL( info ), in );
		g_free( in );
		gtk_label_set_xalign( GTK_LABEL( t ), 0 );
		gtk_label_set_xalign( GTK_LABEL( info ), 0 );
		gtk_widget_add_css_class( info, "dim-label" );
		gtk_box_append( GTK_BOX( box ), t );
		gtk_box_append( GTK_BOX( box ), info );
		if( p->description && *p->description )
		{
			desc = gtk_label_new( p->description );
			gtk_label_set_wrap( GTK_LABEL( desc ), TRUE );
			gtk_label_set_xalign( GTK_LABEL( desc ), 0 );
			gtk_box_append( GTK_BOX( box ), desc );
		}
		gtk_widget_set_margin_top( box, 6 );
		gtk_widget_set_margin_bottom( box, 6 );
		gtk_widget_set_margin_start( box, 6 );
		gtk_list_box_row_set_child( GTK_LIST_BOX_ROW( row ), box );
		g_object_set_data_full( G_OBJECT( row ), "pack-id", g_strdup( p->id ), g_free );
		gtk_list_box_append( GTK_LIST_BOX( pack_list ), row );
	}
	g_list_free_full( all, (GDestroyNotify)pack_free );
}

static void
show_error( const gchar *text )
{
	GtkWidget *d = gtk_message_dialog_new( pack_window, GTK_DIALOG_MODAL, GTK_MESSAGE_ERROR,
										   GTK_BUTTONS_OK, "%s", text );
	gtk_window_set_title( GTK_WINDOW( d ), _("Effect packs") );
	gtk_dialog_run( GTK_DIALOG( d ) );
	gtk_widget_destroy( d );
}

static void
install_clicked( GtkButton *b, img_window_struct *img )
{
	GtkWidget *dlg;
	GtkFileFilter *f;
	gchar *file = NULL;
	(void)b;

	dlg = gtk_file_chooser_dialog_new( _("Choose an effect pack"), pack_window, GTK_FILE_CHOOSER_ACTION_OPEN,
									   _("_Cancel"), GTK_RESPONSE_CANCEL, _("_Install"), GTK_RESPONSE_ACCEPT, NULL );
	f = gtk_file_filter_new();
	gtk_file_filter_set_name( f, _("Effect packs (.zip, .tar.gz)") );
	gtk_file_filter_add_pattern( f, "*.zip" );
	gtk_file_filter_add_pattern( f, "*.ZIP" );
	gtk_file_filter_add_pattern( f, "*.tar.gz" );
	gtk_file_filter_add_pattern( f, "*.tgz" );
	gtk_file_filter_add_pattern( f, "*.tar.xz" );
	gtk_file_chooser_add_filter( GTK_FILE_CHOOSER( dlg ), f );
	if( gtk_dialog_run( GTK_DIALOG( dlg ) ) == GTK_RESPONSE_ACCEPT )
		file = gtk_file_chooser_get_filename( GTK_FILE_CHOOSER( dlg ) );
	gtk_widget_destroy( dlg );
	if( file )
	{
		gchar *err = NULL;
		if( ! img_effect_pack_install( img, file, TRUE, &err ) && err )
		{
			img_message( img, TRUE, "%s\n", err );
			show_error( err );
		}
		g_free( err );
		g_free( file );
		fill_list();
	}
}

static void
remove_clicked( GtkButton *b, img_window_struct *img )
{
	GtkListBoxRow *row = gtk_list_box_get_selected_row( GTK_LIST_BOX( pack_list ) );
	const gchar *id;
	GList *all, *l;
	(void)b;

	if( ! row )
		return;
	id = g_object_get_data( G_OBJECT( row ), "pack-id" );
	all = packs_installed();
	for( l = all; l; l = l->next )
		if( ! g_strcmp0( ( (Pack *)l->data )->id, id ) )
		{
			pack_remove( img, l->data );
			break;
		}
	g_list_free_full( all, (GDestroyNotify)pack_free );
	fill_list();
}

static void
close_clicked( GtkButton *b, GtkWindow *w )
{
	(void)b;
	gtk_window_destroy( w );
}

static void
window_gone( GtkWidget *w, gpointer d )
{
	(void)w; (void)d;
	pack_window = NULL;
	pack_list = NULL;
}

void
img_effect_packs_dialog( GtkWidget *item, img_window_struct *img )
{
	GtkWidget *win, *vbox, *intro, *sw, *bar, *inst, *rem, *close, *empty, *where;
	gchar *w;
	(void)item;

	if( pack_window )
	{
		gtk_window_present( pack_window );
		return;
	}
	win = gtk_window_new();
	pack_window = GTK_WINDOW( win );
	gtk_window_set_title( GTK_WINDOW( win ), _("Effect packs") );
	gtk_window_set_transient_for( GTK_WINDOW( win ), GTK_WINDOW( img->photeko_window ) );
	gtk_window_set_modal( GTK_WINDOW( win ), TRUE );
	gtk_window_set_default_size( GTK_WINDOW( win ), 560, 420 );
	g_signal_connect( win, "destroy", G_CALLBACK( window_gone ), NULL );

	vbox = gtk_box_new( GTK_ORIENTATION_VERTICAL, 8 );
	gtk_widget_set_margin_start( vbox, 12 );
	gtk_widget_set_margin_end( vbox, 12 );
	gtk_widget_set_margin_top( vbox, 12 );
	gtk_widget_set_margin_bottom( vbox, 12 );

	intro = gtk_label_new( _("Effect packs add families of transitions. Choose a pack file (.zip): if it has its source code, Photeko compiles it on this computer; if it comes already compiled, Photeko checks that it fits this computer and asks you first. The new transitions show up in the transition list right away.") );
	gtk_label_set_wrap( GTK_LABEL( intro ), TRUE );
	gtk_label_set_xalign( GTK_LABEL( intro ), 0 );
	gtk_box_append( GTK_BOX( vbox ), intro );

	pack_list = gtk_list_box_new();
	gtk_list_box_set_selection_mode( GTK_LIST_BOX( pack_list ), GTK_SELECTION_SINGLE );
	empty = gtk_label_new( _("No effect pack installed yet.") );
	gtk_widget_add_css_class( empty, "dim-label" );
	gtk_widget_set_margin_top( empty, 24 );
	gtk_list_box_set_placeholder( GTK_LIST_BOX( pack_list ), empty );
	sw = gtk_scrolled_window_new();
	gtk_scrolled_window_set_child( GTK_SCROLLED_WINDOW( sw ), pack_list );
	gtk_scrolled_window_set_policy( GTK_SCROLLED_WINDOW( sw ), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC );
	gtk_widget_set_vexpand( sw, TRUE );
	gtk_widget_add_css_class( sw, "frame" );
	gtk_box_append( GTK_BOX( vbox ), sw );

	w = g_strdup_printf( _("Installed in %s. To make your own pack, start from the template in the effect-packs folder of Photeko's source."), "~/.photeko" );
	where = gtk_label_new( w );
	g_free( w );
	gtk_label_set_wrap( GTK_LABEL( where ), TRUE );
	gtk_label_set_xalign( GTK_LABEL( where ), 0 );
	gtk_widget_add_css_class( where, "dim-label" );
	gtk_box_append( GTK_BOX( vbox ), where );

	bar = gtk_box_new( GTK_ORIENTATION_HORIZONTAL, 6 );
	inst = gtk_button_new_with_mnemonic( _("_Install pack…") );
	rem = gtk_button_new_with_mnemonic( _("_Remove") );
	close = gtk_button_new_with_mnemonic( _("_Close") );
	gtk_widget_add_css_class( inst, "suggested-action" );
	gtk_widget_set_hexpand( close, TRUE );
	gtk_widget_set_halign( close, GTK_ALIGN_END );
	g_signal_connect( inst, "clicked", G_CALLBACK( install_clicked ), img );
	g_signal_connect( rem, "clicked", G_CALLBACK( remove_clicked ), img );
	g_signal_connect( close, "clicked", G_CALLBACK( close_clicked ), win );
	gtk_box_append( GTK_BOX( bar ), inst );
	gtk_box_append( GTK_BOX( bar ), rem );
	gtk_box_append( GTK_BOX( bar ), close );
	gtk_box_append( GTK_BOX( vbox ), bar );

	gtk_window_set_child( GTK_WINDOW( win ), vbox );
	fill_list();
	gtk_window_present( GTK_WINDOW( win ) );
}
