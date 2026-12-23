.section .rodata
.macro embed symbol, path
.balign 4
.global font_\symbol
font_\symbol:
.incbin "\path"
.Lend\@:
.balign 4
.global font_\symbol\()_len
font_\symbol\()_len:
.long .Lend\@ - font_\symbol
.endm
embed dotgothic,fonts/DotGothic16-Regular.ttf
embed kosugi,fonts/Kosugi-Regular.ttf
embed noto,fonts/NotoSansJP-Thin.ttf
embed tahoma,fonts/wine_tahoma.ttf
