/* The pictures of the themes for Appearance (tools/themeviews.py). */
    .section .rodata.theme_views, "a"
    .balign 16
    .global theme_views_start
    .global theme_views_end
theme_views_start:
    .incbin "art/themes/views.jpg"
theme_views_end:

    .global paper_views_start
    .global paper_views_end
paper_views_start:
    .incbin "art/themes/papers.jpg"
paper_views_end:

/* and the music of the welcome (tools/welcomemusic.py) */
    .global welcome_tune_start
    .global welcome_tune_end
welcome_tune_start:
    .incbin "art/welcome/welcome.mp3"
welcome_tune_end:

/* and the large icons (tools/iconpack.py) */
    .global icon_pack_start
    .global icon_pack_end
icon_pack_start:
    .incbin "art/icons/pack.bin"
icon_pack_end:
