/*
 *  Copyright (c) 2011 Robert Chéramy   <robert@cheramy.net>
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

/**** How to add a new video format ***
Adding a new video format is quite easy: you have to add an entry to video_format_lists.
This entry includes:
gchar *name;                The name of the video format. As it will be
                            displayed in the UI, wrap it with gettext_noop
gchar *config_name;         The name to use to store it in the project file.
gchar *ffmpeg_option;       The options (NOT Size/Aspect Ratio/Bitrate/FPS)
                            you have to give ffmpeg to produce a video in this format.
struct video_size *sizelist;                A list of Available video sizes for this
                                            format (mandatory).
struct aspect_ratio *aspect_ratio_list;     A list of Available aspect ratios for
                                            this format or NULL if not needed.
struct video_bitrate *bitratelist;          A list of Bitrates available for this
                                            format or NULL if not needed.
struct video_fps *fps_list;                 A list of Frames per second available
                                            for this format (mandatory)
gchar **file_extensions;                    A list of file extensions used by this format,
                                            the first one is the default one.

Lists must be defined separatly and end with the attribute name = NULL.

Have fun !
*/

#include "video_formats.h"
#include "support.h"
/* As you cant use gettext in the video format declaration,
    we use gettext_noop to mark them,
    and explicitly call gettext when using the strings. */
#define gettext_noop(string) string

/* Define video formats */
struct aspect_ratio aspect_ratio_list[] = {
    {"Old TV 4:3", "4/3"},
    {"New TV 16:9", "16/9"},
    {NULL}
};

struct video_size VOB_size_list[] = {
    /* name, x, y, fps, ratio. bitrate, */
    {"720 x 576 PAL",   720,  576,   0, -1, -1},
    {"720 x 480 NTSC",  720,  480,   1, -1, -1},
    {"1280 x 720 HD",  1280,  720,  -1, -1, -1},
    {"1920 x 1080 HD", 1920, 1080,  -1, -1, -1},
    {NULL}
};

struct video_fps VOB_fps_list[] = {
    {"25 (PAL)", "-target pal-dvd", 25, 1},
    {"30 (NTSC)", "-target ntsc-dvd", 30000, 1001},
    {NULL}
};

gchar *VOB_extensions[] = {
    ".vob",
    ".mpg",
    NULL
};

struct video_size OGV_size_list[] = {
    {"320 x 240 4:3",   320, 240, -1,  0, 1},
    {"400 x 300",       400, 300, -1, -1, 1},
    {"512 x 384",       512, 384, -1, -1, 1},
    {"640 x 480",       640, 480, -1, -1, 1},
    {"800 x 600",       800, 600, -1, -1, 1},
    {"320 x 180 16:9",  320, 180, -1,  1, 1},
    {"400 x 225",       400, 225, -1, -1, 1},
    {"512 x 288",       512, 288, -1, -1, 1},
    {"640 x 360",       640, 360, -1, -1, 1},
    {"854 x 480",       854, 480, -1, -1, 1},
    {NULL}
};

struct video_bitrate OGV_bitrate_list[] = {
    {gettext_noop("512 kbps (low)"), "512k"},
    {gettext_noop("1024 kbps (medium)"), "1024k"},
    {gettext_noop("2048 kbps (high)"), "2048k"},
    {NULL}
};

struct video_fps OGV_fps_list[] = {
    {"30", "", 30, 1},
    {NULL}
};

gchar *OGV_extensions[] = {
    ".ogv",
    NULL
};

struct video_size FLV_size_list[] = {
    {"320 x 240 4:3",   320, 240, -1,  0, 1},
    {"400 x 300",       400, 300, -1, -1, 1},
    {"512 x 384",       512, 384, -1, -1, 1},
    {"640 x 480",       640, 480, -1, -1, 1},
    {"800 x 600",       800, 600, -1, -1, 1},
    {"320 x 180 16:9",  320, 180, -1,  1, 1},
    {"400 x 225",       400, 225, -1, -1, 1},
    {"512 x 288",       512, 288, -1, -1, 1},
    {"640 x 360",       640, 360, -1, -1, 1},
    {"854 x 480",       854, 480, -1, -1, 1},
    {NULL}
};

struct video_bitrate FLV_bitrate_list[] = {
    {gettext_noop("384 kbps (low)"), "384k"},
    {gettext_noop("768 kbps (medium)"), "768k"},
    {gettext_noop("1536 kbps (high)"), "1536k"},
    {NULL}
};

gchar *FLV_extensions[] = {
    ".flv",
    NULL
};

struct video_size x3GP_size_list[] = {
    {"128 x 96",     128,   96, -1, -1, -1},
    {"176 x 144",    176,  144, -1, -1, -1},
    {"352 x 288",    352,  288, -1, -1, -1},
    {"704 x 576",    704,  576, -1, -1, -1},
    {"1408 x 1152", 1408, 1152, -1, -1, -1},
    {NULL}
};

struct video_fps x3GP_fps_list[] = {
    {"25", "", 25, 1},
    {NULL}
};

gchar *x3GP_extensions[] = {
    ".3gp",
    NULL
};

/* Modern formats: MP4 (H.264 / H.265) and WebM (VP9).
 * Sizes cover the usual targets for social networks, video sites and
 * academic presentations. Pixels are always square, so no aspect ratio
 * list is needed. */
struct video_size modern_size_list[] = {
    /* name, x, y, fps, ratio, quality */
    {"YouTube / Full HD 1920x1080 (16:9)",   1920, 1080, 2, -1, 1},
    {"YouTube 4K 3840x2160 (16:9)",          3840, 2160, 2, -1, 1},
    {"HD 1280x720 (16:9) - classes, e-mail", 1280,  720, 2, -1, 1},
    {"Reels / TikTok / Shorts 1080x1920 (9:16)", 1080, 1920, 2, -1, 1},
    {"Stories / WhatsApp status 720x1280 (9:16)", 720, 1280, 2, -1, 1},
    {"Instagram feed 1080x1350 (4:5)",       1080, 1350, 2, -1, 1},
    {"Square 1080x1080 (1:1)",               1080, 1080, 2, -1, 1},
    {"SD 854x480 (16:9) - small file",        854,  480, 2, -1, 2},
    {NULL}
};

struct video_fps modern_fps_list[] = {
    {"24", "", 24, 1},
    {"25", "", 25, 1},
    {"30", "", 30, 1},
    {"60", "", 60, 1},
    {NULL}
};

/* For these formats the "bitrate" combo is a quality preset. A value that
 * starts with '-' is passed to ffmpeg as it is. */
struct video_bitrate x264_quality_list[] = {
    {gettext_noop("High quality (large file)"),   "-crf 18"},
    {gettext_noop("Balanced (recommended)"),      "-crf 22"},
    {gettext_noop("Small file (e-mail, chat)"),   "-crf 28"},
    {NULL}
};

struct video_bitrate vp9_quality_list[] = {
    {gettext_noop("High quality (large file)"),   "-crf 24 -b:v 0"},
    {gettext_noop("Balanced (recommended)"),      "-crf 31 -b:v 0"},
    {gettext_noop("Small file (e-mail, chat)"),   "-crf 38 -b:v 0"},
    {NULL}
};

gchar *x264_extensions[] = {
    ".mp4",
    ".mkv",
    NULL
};

gchar *webm_extensions[] = {
    ".webm",
    NULL
};

struct video_format video_format_list[] = {
    /* name, config_name, ffmpeg_option, sizelist,
            aspect_ratio_list, bitratelist, fps_list, file_extensions */
    /* Modern formats first: the first entry is the default one.
     * x264/x265 keep their old config names so that old projects load. */
    {gettext_noop("MP4 - H.264 + AAC (YouTube, Instagram, TikTok, WhatsApp)"), "x264",
        "-c:v libx264 -preset medium "
        "-pix_fmt yuv420p "          /* plays everywhere */
        "-movflags +faststart "      /* starts playing before download ends */
        "-c:a aac -b:a 192k -ar 48000 -ac 2 ",
        modern_size_list, NULL, x264_quality_list, modern_fps_list,
        x264_extensions
    },
    {gettext_noop("WebM - VP9 + Opus (web, Wikipedia, Moodle)"), "webm",
        "-c:v libvpx-vp9 -row-mt 1 -deadline good -cpu-used 2 "
        "-pix_fmt yuv420p "
        "-c:a libopus -b:a 160k -ar 48000 -ac 2 ",
        modern_size_list, NULL, vp9_quality_list, modern_fps_list,
        webm_extensions
    },
    {gettext_noop("MP4 - H.265/HEVC + AAC (smaller files, Apple)"), "x265",
        "-c:v libx265 -preset medium -tag:v hvc1 "
        "-pix_fmt yuv420p "
        "-movflags +faststart "
        "-c:a aac -b:a 192k -ar 48000 -ac 2 ",
        modern_size_list, NULL, x264_quality_list, modern_fps_list,
        x264_extensions
    },

    /* Legacy formats */
    {gettext_noop("VOB (DVD Video)"), "VOB",
        "-bf 2 " /* use 2 B-Frames */
        /* target is set with aspect ratio: pal-dvd or ntsc-dvd */
        , VOB_size_list, aspect_ratio_list, NULL, VOB_fps_list,
        VOB_extensions
    },

    {gettext_noop("OGV (Theora Vorbis)"), "OGV",
        "-f ogg "
        "-c:v libtheora -c:a libvorbis "
        , OGV_size_list, aspect_ratio_list, OGV_bitrate_list, OGV_fps_list,
        OGV_extensions
    },

    {gettext_noop("FLV (Flash Video)"), "FLV",
        "-f flv -c:v flv -c:a libmp3lame "
        "-b:a 56k "     /* audio bitrate */
        "-ar 22050 "    /* audio sampling frequency*/
        "-ac 1 "        /* number of audio channels */
        , FLV_size_list, aspect_ratio_list, FLV_bitrate_list, OGV_fps_list,
        FLV_extensions
    },

    {gettext_noop("3GP (Mobile Phones)"), "3GP",
        "-f 3gp -c:v h263 -c:a aac "
        "-b:v 192k "                  /* bitrate */
        "-b:a 32k -ar 8000 -ac 1 "  /* audio bitrate, sampling frequency and number of channels */
        , x3GP_size_list, NULL, NULL, x3GP_fps_list,
        x3GP_extensions
    },
    {NULL}
};
