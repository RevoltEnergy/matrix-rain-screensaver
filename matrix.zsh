#!/bin/zsh

if [[ ! -t 1 || ! -t 0 || ${TERM:-dumb} == dumb ]]; then
  print -u2 -- 'Запустіть цей скрипт в інтерактивному терміналі.'
  exit 1
fi

zmodload zsh/zselect || exit 1
setopt multibyte

# Halfwidth and fullwidth katakana use one and two terminal cells, respectively.
near_glyphs='アイウエオカキクケコサシスセソタチツテトナニヌネノハヒフヘホマミムメモヤユヨラリルレロワヲン０１２３４５６７８９ＡＥＪＫＮＲＳＴＸＹＺ＊＋：－＝＜＞［］｛｝｜＿／＼＂'
far_glyphs='ｱｲｳｴｵｶｷｸｹｺｻｼｽｾｿﾀﾁﾂﾃﾄﾅﾆﾇﾈﾉﾊﾋﾌﾍﾎﾏﾐﾑﾒﾓﾔﾕﾖﾗﾘﾙﾚﾛﾜｦﾝ0123456789AEJKNRSTXYZ*+:-=<>[]{}|_/\"'
if (( ${#near_glyphs} != ${#far_glyphs} )); then
  print -u2 -- 'Для японських символів запустіть скрипт із локаллю UTF-8.'
  exit 1
fi

esc=$'\e['
typeset -a near_colors far_colors heads speeds lengths layers
near_colors=( '232;255;235' '100;255;31' '32;185;27' '8;76;17' )
far_colors=( '110;202;119' '39;166;48' '19;112;34' '6;49;14' )
typeset -A cells
typeset -i width height tick=0 new_width new_height resized phase
typeset -i col head speed length start mid tail row layer age shade
typeset glyphs glyph key color frame

trap 'printf "\e[0m\e[?25h\e[?1049l"' EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
trap 'exit 129' HUP

reset_stream() {
  if (( layers[col] )); then
    speeds[col]=$(( 1 + RANDOM % 3 ))
    lengths[col]=$(( 10 + RANDOM % 16 ))
  else
    speeds[col]=$(( 3 + RANDOM % 3 ))
    lengths[col]=$(( 7 + RANDOM % 9 ))
  fi
  heads[col]=$(( -(RANDOM % 24) ))
}

paint_cell() {
  local -i paint_row=$1 repaint=$2
  (( paint_row >= 1 && paint_row <= height )) || return 0

  key="$paint_row,$col"
  glyph=${cells[$key]}
  if (( repaint )) || [[ -z $glyph ]]; then
    glyph=${glyphs[RANDOM % ${#glyphs} + 1]}
    cells[$key]=$glyph
  fi

  age=$(( head - paint_row ))
  if (( age == 0 )); then
    shade=1
  elif (( age < start )); then
    shade=2
  elif (( age < mid )); then
    shade=3
  else
    shade=4
  fi

  if (( layer )); then
    color=${near_colors[shade]}
  else
    color=${far_colors[shade]}
  fi
  frame+="${esc}${paint_row};${col}H${esc}38;2;${color}m${glyph}"
}

printf '\e[?1049h\e[?25l'

while true; do
  resized=0
  if (( tick % 10 == 0 )); then
    terminal_size=$(stty size) || exit 1
    read -r new_height new_width <<< "$terminal_size"
    (( new_height = new_height > 0 ? new_height : 24 ))
    (( new_width = new_width > 0 ? new_width : 80 ))
  fi

  if (( new_height != height || new_width != width )); then
    height=$new_height
    width=$new_width
    cells=()
    resized=1
    phase=$(( RANDOM % 2 ))
    printf '\e[0;40m\e[2J'
    for (( col=1; col+1<width; col+=2 )); do
      layers[col]=$(( (col / 2 + phase) % 3 != 0 ))
      reset_stream
      # Spread initial streams vertically so rain appears immediately.
      heads[col]=$(( 1 + RANDOM % height ))
    done
  fi

  (( ++tick ))
  frame=''
  # Reserve two cells per stream so wide glyphs never overlap adjacent columns.
  for (( col=1; col+1<width; col+=2 )); do
    head=${heads[col]}
    speed=${speeds[col]}
    length=${lengths[col]}
    layer=${layers[col]}
    start=$(( length / 3 ))
    mid=$(( 2 * length / 3 ))
    glyphs=$far_glyphs
    (( layer )) && glyphs=$near_glyphs

    if (( resized )); then
      for (( row=head-length+1; row<=head; row++ )); do
        paint_cell "$row" 1
      done
    fi

    if (( tick % speed == 0 )); then
      head=$(( ++heads[col] ))
      tail=$(( head - length ))
      if (( tail >= 1 && tail <= height )); then
        frame+="${esc}${tail};${col}H  "
        unset "cells[$tail,$col]"
      fi

      paint_cell "$(( head - mid ))" 0
      paint_cell "$(( head - start ))" 0
      paint_cell "$(( head - 1 ))" 0
      paint_cell "$head" 1

      if (( tail >= height )); then
        reset_stream
        continue
      fi
    fi

    # Some glyphs change in place between stream advances.
    if (( RANDOM % 4 == 0 )); then
      row=$(( head - RANDOM % length ))
      paint_cell "$row" 1
    fi
  done

  printf '%s' "$frame"
  zselect -t 5
done
