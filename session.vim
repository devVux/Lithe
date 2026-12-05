let SessionLoad = 1
let s:so_save = &g:so | let s:siso_save = &g:siso | setg so=0 siso=0 | setl so=-1 siso=-1
let v:this_session=expand("<sfile>:p")
doautoall SessionLoadPre
silent only
silent tabonly
cd ~/dev/Lithe
if expand('%') == '' && !&modified && line('$') <= 1 && getline(1) == ''
  let s:wipebuf = bufnr('%')
endif
let s:shortmess_save = &shortmess
set shortmess+=aoO
badd +1 ~/dev/Lithe
badd +68 Lithe/include/Lithe/Renderer/RenderSystem.hpp
badd +409 Lithe/src/Renderer/RenderSystem.cpp
badd +483 Lithe/include/Lithe/Renderer/RenderGraph.hpp
badd +230 Lithe/include/Lithe/Renderer/ResourceManager.hpp
badd +116 Lithe/include/Lithe/Renderer/Allocator.hpp
badd +1423 /usr/include/c++/16/bits/stl_vector.h
badd +99 Lithe/src/Renderer/Allocator.cpp
badd +88 Lithe/include/Lithe/Renderer/ForwardDecls.hpp
badd +104 Lithe/include/Lithe/Renderer/DeviceUploadStrategy.hpp
badd +40 Lithe/assets/shaders/vertex.glsl
badd +27 Lithe/include/Lithe/Core/RenderPacket.hpp
badd +17 Lithe/include/Lithe/Core/IResourceRepository.hpp
badd +3746 /usr/include/vulkan/vulkan_core.h
badd +98 /usr/include/c++/16/bits/invoke.h
badd +995 /usr/include/c++/16/expected
badd +75 dap-src://1/1003/
argglobal
%argdel
$argadd ~/dev/Lithe
edit Lithe/src/Renderer/RenderSystem.cpp
let s:save_splitbelow = &splitbelow
let s:save_splitright = &splitright
set splitbelow splitright
wincmd _ | wincmd |
vsplit
1wincmd h
wincmd w
let &splitbelow = s:save_splitbelow
let &splitright = s:save_splitright
wincmd t
let s:save_winminheight = &winminheight
let s:save_winminwidth = &winminwidth
set winminheight=0
set winheight=1
set winminwidth=0
set winwidth=1
exe 'vert 1resize ' . ((&columns * 111 + 112) / 224)
exe 'vert 2resize ' . ((&columns * 112 + 112) / 224)
argglobal
balt Lithe/include/Lithe/Renderer/ResourceManager.hpp
setlocal foldmethod=syntax
setlocal foldexpr=0
setlocal foldmarker={{{,}}}
setlocal foldignore=#
setlocal foldlevel=2
setlocal foldminlines=1
setlocal foldnestmax=20
setlocal foldenable
44
sil! normal! zo
51
sil! normal! zc
60
sil! normal! zc
67
sil! normal! zo
93
sil! normal! zo
97
sil! normal! zo
108
sil! normal! zo
125
sil! normal! zo
139
sil! normal! zo
159
sil! normal! zo
186
sil! normal! zo
221
sil! normal! zo
234
sil! normal! zo
243
sil! normal! zo
268
sil! normal! zo
321
sil! normal! zo
324
sil! normal! zo
331
sil! normal! zo
335
sil! normal! zo
338
sil! normal! zo
352
sil! normal! zo
357
sil! normal! zo
358
sil! normal! zo
366
sil! normal! zo
403
sil! normal! zo
404
sil! normal! zo
407
sil! normal! zo
421
sil! normal! zo
423
sil! normal! zo
424
sil! normal! zo
429
sil! normal! zo
466
sil! normal! zo
469
sil! normal! zo
470
sil! normal! zo
495
sil! normal! zo
496
sil! normal! zo
504
sil! normal! zo
513
sil! normal! zo
514
sil! normal! zo
522
sil! normal! zo
536
sil! normal! zo
537
sil! normal! zo
543
sil! normal! zo
618
sil! normal! zo
619
sil! normal! zo
751
sil! normal! zo
776
sil! normal! zo
421
sil! normal! zo
423
sil! normal! zo
424
sil! normal! zo
429
sil! normal! zo
466
sil! normal! zo
469
sil! normal! zo
470
sil! normal! zo
495
sil! normal! zo
496
sil! normal! zo
504
sil! normal! zo
513
sil! normal! zo
514
sil! normal! zo
522
sil! normal! zo
536
sil! normal! zo
537
sil! normal! zo
543
sil! normal! zo
618
sil! normal! zo
619
sil! normal! zo
751
sil! normal! zo
776
sil! normal! zo
824
sil! normal! zo
826
sil! normal! zo
830
sil! normal! zo
839
sil! normal! zo
917
sil! normal! zo
935
sil! normal! zo
946
sil! normal! zo
963
sil! normal! zo
989
sil! normal! zo
998
sil! normal! zo
1012
sil! normal! zo
1018
sil! normal! zo
824
sil! normal! zo
826
sil! normal! zo
830
sil! normal! zo
839
sil! normal! zo
917
sil! normal! zo
935
sil! normal! zo
946
sil! normal! zo
963
sil! normal! zo
989
sil! normal! zo
998
sil! normal! zo
1012
sil! normal! zo
1018
sil! normal! zo
421
sil! normal! zo
423
sil! normal! zo
424
sil! normal! zo
429
sil! normal! zo
466
sil! normal! zo
469
sil! normal! zo
470
sil! normal! zo
495
sil! normal! zo
496
sil! normal! zo
504
sil! normal! zo
513
sil! normal! zo
514
sil! normal! zo
522
sil! normal! zo
536
sil! normal! zo
537
sil! normal! zo
543
sil! normal! zo
618
sil! normal! zo
619
sil! normal! zo
751
sil! normal! zo
776
sil! normal! zo
824
sil! normal! zo
826
sil! normal! zo
830
sil! normal! zo
839
sil! normal! zo
917
sil! normal! zo
935
sil! normal! zo
946
sil! normal! zo
963
sil! normal! zo
989
sil! normal! zo
998
sil! normal! zo
1012
sil! normal! zo
1018
sil! normal! zo
let s:l = 409 - ((33 * winheight(0) + 23) / 47)
if s:l < 1 | let s:l = 1 | endif
keepjumps exe s:l
normal! zt
keepjumps 409
normal! 025|
lcd ~/dev/Lithe
wincmd w
argglobal
if bufexists(fnamemodify("~/dev/Lithe/Lithe/include/Lithe/Renderer/Allocator.hpp", ":p")) | buffer ~/dev/Lithe/Lithe/include/Lithe/Renderer/Allocator.hpp | else | edit ~/dev/Lithe/Lithe/include/Lithe/Renderer/Allocator.hpp | endif
if &buftype ==# 'terminal'
  silent file ~/dev/Lithe/Lithe/include/Lithe/Renderer/Allocator.hpp
endif
balt ~/dev/Lithe/Lithe/src/Renderer/RenderSystem.cpp
setlocal foldmethod=syntax
setlocal foldexpr=0
setlocal foldmarker={{{,}}}
setlocal foldignore=#
setlocal foldlevel=2
setlocal foldminlines=1
setlocal foldnestmax=20
setlocal foldenable
12
sil! normal! zo
38
sil! normal! zo
114
sil! normal! zo
122
sil! normal! zo
127
sil! normal! zo
128
sil! normal! zo
145
sil! normal! zo
152
sil! normal! zo
153
sil! normal! zo
157
sil! normal! zo
170
sil! normal! zo
188
sil! normal! zo
189
sil! normal! zo
219
sil! normal! zo
245
sil! normal! zo
257
sil! normal! zo
258
sil! normal! zo
278
sil! normal! zo
288
sil! normal! zo
170
sil! normal! zo
188
sil! normal! zo
189
sil! normal! zo
219
sil! normal! zo
245
sil! normal! zo
257
sil! normal! zo
258
sil! normal! zo
278
sil! normal! zo
288
sil! normal! zo
let s:l = 181 - ((35 * winheight(0) + 23) / 47)
if s:l < 1 | let s:l = 1 | endif
keepjumps exe s:l
normal! zt
keepjumps 181
normal! 019|
lcd ~/dev/Lithe
wincmd w
exe 'vert 1resize ' . ((&columns * 111 + 112) / 224)
exe 'vert 2resize ' . ((&columns * 112 + 112) / 224)
tabnext 1
if exists('s:wipebuf') && len(win_findbuf(s:wipebuf)) == 0 && getbufvar(s:wipebuf, '&buftype') isnot# 'terminal'
  silent exe 'bwipe ' . s:wipebuf
endif
unlet! s:wipebuf
set winheight=1 winwidth=20
let &shortmess = s:shortmess_save
let &winminheight = s:save_winminheight
let &winminwidth = s:save_winminwidth
let s:sx = expand("<sfile>:p:r")."x.vim"
if filereadable(s:sx)
  exe "source " . fnameescape(s:sx)
endif
let &g:so = s:so_save | let &g:siso = s:siso_save
set hlsearch
nohlsearch
doautoall SessionLoadPost
unlet SessionLoad
" vim: set ft=vim :
