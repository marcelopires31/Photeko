/*
 *  Copyright (c) 2026 Photeko contributors
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 */

/* Effect packs: extra transition families that the user installs from a
 * .zip (or .tar.gz). A pack holds pack.ini and either the C source of its
 * plugin, which Photeko compiles, or the plugin already compiled (.so).
 * Packs live in ~/.photeko: plugins/<id>.so, pixmaps/photeko-<n>.png/.gif
 * and packs/<id>/pack.ini (what was installed, so it can be removed). */

#ifndef PHOTEKO_EFFECTPACKS_H
#define PHOTEKO_EFFECTPACKS_H

#include "photeko.h"

/* Version of the plugin interface that packs are written for */
#define IMG_PACK_API         1
/* Transition numbers below this are kept for Photeko's own families */
#define IMG_PACK_FIRST_ID    1000

void     img_effect_packs_dialog( GtkWidget *item, img_window_struct *img );

/* Installs @file; returns FALSE and sets @error (to show) when it cannot */
gboolean img_effect_pack_install( img_window_struct *img, const gchar *file,
								  gboolean ask, gchar **error );

/* Name of the installed pack that gives transition @id, or NULL (free it) */
gchar   *img_effect_pack_for_id( gint id );

#endif
