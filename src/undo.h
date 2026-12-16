/*
 * Photeko - undo and redo (snapshots of the project)
 */
#ifndef PHOTEKO_UNDO_H
#define PHOTEKO_UNDO_H

#include <gtk/gtk.h>
#include "photeko.h"

void     img_undo_reset( img_window_struct *img );        /* project opened, closed or new: start a new history */
void     img_undo_note_change( img_window_struct *img );  /* something changed (called by img_taint_project) */
void     img_undo_mark_saved( img_window_struct *img );
void     img_undo_do( img_window_struct *img );
void     img_redo_do( img_window_struct *img );
gboolean img_undo_handle_key( img_window_struct *img, guint keyval, GdkModifierType state );

/* Automatic saving and recovery after a crash */
void     img_autosave_start( img_window_struct *img );
void     img_autosave_note_change( void );
void     img_autosave_clear( void );     /* only the copy written by this session */
void     img_autosave_discard( void );   /* any copy */
gboolean img_autosave_available( gchar **when, gchar **project );
void     img_autosave_recover( img_window_struct *img, const gchar *project );
GtkWidget *img_undo_menu_new( img_window_struct *img );

#endif
