/*
 *  Copyright (c) 2009-2020 Giuseppe Torelli <colossus73@gmail.com>
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 */

#ifndef __PHOTEKO_TRANSITION_PICKER_H__
#define __PHOTEKO_TRANSITION_PICKER_H__

#include <gtk/gtk.h>

/* Grid based chooser that drives the (hidden) transitions combo box */
GtkWidget *img_transition_picker_new( GtkWidget *combo );

/* Call after the video category changed */
void img_transition_picker_refresh( void );

#endif
