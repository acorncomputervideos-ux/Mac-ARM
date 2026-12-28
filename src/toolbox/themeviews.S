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
