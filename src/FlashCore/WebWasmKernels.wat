(module
  (memory (export "memory") 1 512)

  (func $clamp_index (param $value i32) (param $size i32) (result i32)
    (if (result i32) (i32.lt_s (local.get $value) (i32.const 0))
      (then (i32.const 0))
      (else
        (if (result i32) (i32.ge_s (local.get $value) (local.get $size))
          (then (i32.sub (local.get $size) (i32.const 1)))
          (else (local.get $value))))))

  (func $wrap_index (param $value i32) (param $size i32) (result i32)
    (local $index i32)
    (local.set $index (i32.rem_s (local.get $value) (local.get $size)))
    (select (i32.add (local.get $index) (local.get $size)) (local.get $index)
      (i32.lt_s (local.get $index) (i32.const 0))))

  (func $offset (param $pixel i32) (param $shift i32) (param $scale f64) (result i32)
    (local $delta f64) (local $whole f64)
    (if (i32.lt_s (local.get $shift) (i32.const 0)) (then (return (i32.const 0))))
    (local.set $delta
      (f64.mul (local.get $scale) (f64.convert_i32_s
        (i32.sub (i32.and (i32.shr_u (local.get $pixel) (local.get $shift)) (i32.const 255)) (i32.const 128)))))
    (local.set $whole (f64.floor (local.get $delta)))
    ;; Math.round rounds exact half positions towards positive infinity.
    (i32.add (i32.trunc_sat_f64_s (local.get $whole))
      (f64.ge (f64.sub (local.get $delta) (local.get $whole)) (f64.const 0.5))))

  (func (export "displace")
    (param $source i32) (param $map i32) (param $out i32)
    (param $source_width i32) (param $source_height i32) (param $map_width i32) (param $map_height i32)
    (param $left i32) (param $top i32) (param $width i32) (param $height i32)
    (param $map_left i32) (param $map_top i32) (param $shift_x i32) (param $shift_y i32)
    (param $scale_x f64) (param $scale_y f64) (param $mode i32) (param $edge i32)
    (param $rows i32)
    (local $x i32) (local $y i32) (local $mx i32) (local $my i32)
    (local $sx i32) (local $sy i32) (local $right i32) (local $bottom i32)
    (local $pixel i32)
    (local.set $right (i32.add (local.get $left) (local.get $width)))
    (local.set $bottom (i32.add (local.get $top) (local.get $height)))
    (local.set $y (local.get $top))
    (loop $rows
      (local.set $my (i32.sub (local.get $y) (local.get $map_top)))
      (local.set $x (local.get $left))
      (loop $cols
        (local.set $mx (i32.sub (local.get $x) (local.get $map_left)))
        (local.set $sx (local.get $x))
        (local.set $sy (local.get $y))
        (if (i32.and (i32.lt_u (local.get $mx) (local.get $map_width))
                     (i32.lt_u (local.get $my) (local.get $map_height)))
          (then
            (local.set $pixel
              (i32.load (i32.add (local.get $map) (i32.shl
                (i32.add (local.get $mx) (i32.mul (local.get $my) (local.get $map_width))) (i32.const 2)))))
            (local.set $sx (i32.add (local.get $sx)
              (call $offset (local.get $pixel) (local.get $shift_x) (local.get $scale_x))))
            (local.set $sy (i32.add (local.get $sy)
              (call $offset (local.get $pixel) (local.get $shift_y) (local.get $scale_y))))))
        (block $store
          (if (i32.or (i32.ge_u (local.get $sx) (local.get $source_width))
                      (i32.ge_u (local.get $sy) (local.get $source_height)))
            (then
              (if (i32.eq (local.get $mode) (i32.const 3))
                (then
                  (local.set $pixel (local.get $edge))
                  (br $store)))
              (if (i32.eq (local.get $mode) (i32.const 2))
                (then
                  (local.set $sx (local.get $x))
                  (local.set $sy (local.get $y)))
                (else (if (i32.eq (local.get $mode) (i32.const 1))
                  (then
                    (local.set $sx (call $clamp_index (local.get $sx) (local.get $source_width)))
                    (local.set $sy (call $clamp_index (local.get $sy) (local.get $source_height))))
                  (else
                    (local.set $sx (call $wrap_index (local.get $sx) (local.get $source_width)))
                    (local.set $sy (call $wrap_index (local.get $sy) (local.get $source_height)))))))))
          ;; A non-zero table maps real source rows to their rolling
          ;; scratch addresses. Edge modes still use original dimensions.
          (local.set $pixel
            (i32.load (i32.add (i32.shl (local.get $sx) (i32.const 2))
              (if (result i32) (local.get $rows)
                (then (i32.load (i32.add (local.get $rows) (i32.shl (local.get $sy) (i32.const 2)))))
                (else (i32.add (local.get $source) (i32.shl
                  (i32.mul (local.get $sy) (local.get $source_width)) (i32.const 2)))))))))
        (i32.store (local.get $out) (local.get $pixel))
        (local.set $out (i32.add (local.get $out) (i32.const 4)))
        (local.set $x (i32.add (local.get $x) (i32.const 1)))
        (br_if $cols (i32.lt_s (local.get $x) (local.get $right))))
      (local.set $y (i32.add (local.get $y) (i32.const 1)))
      (br_if $rows (i32.lt_s (local.get $y) (local.get $bottom)))))

  (func $tint_channels (param $channels v128) (param $scale v128) (param $offset v128) (result v128)
    (i32x4.trunc_sat_f64x2_u_zero
      (f64x2.min (f64x2.splat (f64.const 255))
        (f64x2.nearest (f64x2.add (local.get $offset)
          (f64x2.mul (f64x2.mul (f64x2.convert_low_i32x4_u (local.get $channels)) (local.get $scale))
            (f64x2.splat (f64.const 0.00390625))))))))

  (func (export "colorCoverage") (param $end i32) (param $rgba i32)
    (local $at i32) (local $last i32) (local $pixels v128) (local $paint v128) (local $pixel i32)
    (local.set $last (i32.and (local.get $end) (i32.const -16)))
    (local.set $paint (i32x4.splat (local.get $rgba)))
    (block $vectors_done
      (br_if $vectors_done (i32.eqz (local.get $last)))
      (loop $vectors
        (local.set $pixels (v128.load (local.get $at)))
        (v128.store (local.get $at)
          (v128.bitselect (local.get $paint)
            (v128.and (local.get $pixels) (i32x4.splat (i32.const 0xffffff)))
            (i32x4.ge_u (i32x4.shr_u (local.get $pixels) (i32.const 24)) (i32x4.splat (i32.const 128)))))
        (local.set $at (i32.add (local.get $at) (i32.const 16)))
        (br_if $vectors (i32.lt_u (local.get $at) (local.get $last)))))
    (block $tail_done
      (br_if $tail_done (i32.ge_u (local.get $at) (local.get $end)))
      (loop $tail
        (local.set $pixel (i32.load (local.get $at)))
        (i32.store (local.get $at) (select (local.get $rgba) (i32.and (local.get $pixel) (i32.const 0xffffff))
          (i32.ge_u (i32.shr_u (local.get $pixel) (i32.const 24)) (i32.const 128))))
        (local.set $at (i32.add (local.get $at) (i32.const 4)))
        (br_if $tail (i32.lt_u (local.get $at) (local.get $end))))))

  (func (export "tint") (param $end i32) (param $crisp i32)
    (param $r f64) (param $g f64) (param $b f64) (param $a f64)
    (param $red f64) (param $green f64) (param $blue f64) (param $alpha f64)
    (local $at i32) (local $opacity i32) (local $channels v128)
    (local $rg_scale v128) (local $ba_scale v128) (local $rg_offset v128) (local $ba_offset v128)
    (local $rg v128) (local $ba v128)
    (local.set $rg_scale (f64x2.replace_lane 1 (f64x2.splat (local.get $r)) (local.get $g)))
    (local.set $ba_scale (f64x2.replace_lane 1 (f64x2.splat (local.get $b)) (local.get $a)))
    (local.set $rg_offset (f64x2.replace_lane 1 (f64x2.splat (local.get $red)) (local.get $green)))
    (local.set $ba_offset (f64x2.replace_lane 1 (f64x2.splat (local.get $blue)) (local.get $alpha)))
    (loop $pixels
      (local.set $opacity (i32.load8_u offset=3 (local.get $at)))
      (if (local.get $crisp)
        (then
          (local.set $opacity (select (i32.const 255) (i32.const 0) (i32.ge_u (local.get $opacity) (i32.const 128))))
          (i32.store8 offset=3 (local.get $at) (local.get $opacity))))
      (if (local.get $opacity)
        (then
          (local.set $channels
            (i32x4.extend_low_i16x8_u (i16x8.extend_low_i8x16_u (v128.load32_zero (local.get $at)))))
          (local.set $rg (call $tint_channels (local.get $channels) (local.get $rg_scale) (local.get $rg_offset)))
          (local.set $ba (call $tint_channels
            (i8x16.shuffle 8 9 10 11 12 13 14 15 0 1 2 3 4 5 6 7 (local.get $channels) (local.get $channels))
            (local.get $ba_scale) (local.get $ba_offset)))
          (v128.store32_lane 0 (local.get $at)
            (i8x16.narrow_i16x8_u
              (i16x8.narrow_i32x4_u
                (i8x16.shuffle 0 1 2 3 4 5 6 7 16 17 18 19 20 21 22 23 (local.get $rg) (local.get $ba))
                (v128.const i32x4 0 0 0 0))
              (v128.const i32x4 0 0 0 0)))))
      (local.set $at (i32.add (local.get $at) (i32.const 4)))
      (br_if $pixels (i32.lt_u (local.get $at) (local.get $end)))))

  ;; The two lanes correspond to adjacent pixels. Preserve the JS order of
  ;; f64 multiplies and adds, including the interpolation at every octave.
  (func $mix (param $a v128) (param $b v128) (param $ratio v128) (result v128)
    (f64x2.add (local.get $a) (f64x2.mul (f64x2.sub (local.get $b) (local.get $a)) (local.get $ratio))))

  (func $gradient_at (param $table i32) (param $gradient i32) (param $index i32) (result i32)
    (i32.add (local.get $gradient)
      (i32.shl (i32.load8_u (i32.add (local.get $table) (local.get $index))) (i32.const 4))))

  (func $accumulate (param $x i32) (param $y i32) (param $width8 i32)
    (param $table i32) (param $gradient i32) (param $row i32) (param $amp v128) (param $fractal i32)
    (local $run i32) (local $key i32) (local $end i32) (local $weights i32)
    (local $top i32) (local $bottom i32) (local $left i32) (local $right i32) (local $g i32)
    (local $dy f64) (local $dy1 f64) (local $sy v128)
    (local $tlx v128) (local $trx v128) (local $blx v128) (local $brx v128)
    (local $tly v128) (local $try v128) (local $bly v128) (local $bry v128)
    (local $i i32) (local $addr i32) (local $dx v128) (local $dx1 v128) (local $sx v128)
    (local $a v128) (local $b v128) (local $value v128)
    (local.set $top (i32.load (local.get $y)))
    (local.set $bottom (i32.load offset=4 (local.get $y)))
    (local.set $dy (f64.load offset=8 (local.get $y)))
    (local.set $dy1 (f64.sub (local.get $dy) (f64.const 1)))
    (local.set $sy (v128.load64_splat offset=16 (local.get $y)))
    (local.set $weights (i32.add (local.get $x) (local.get $width8)))
    (local.set $run (i32.add (local.get $weights) (local.get $width8)))
    (loop $cells
      (local.set $key (i32.load (local.get $run)))
      (local.set $run (i32.add (local.get $run) (i32.const 4)))
      (local.set $end (i32.shl (i32.shr_u (local.get $key) (i32.const 16)) (i32.const 3)))
      (local.set $left (i32.and (local.get $key) (i32.const 255)))
      (local.set $right (i32.and (i32.shr_u (local.get $key) (i32.const 8)) (i32.const 255)))
      (local.set $g (call $gradient_at (local.get $table) (local.get $gradient)
        (i32.add (local.get $left) (local.get $top))))
      (local.set $tlx (v128.load64_splat (local.get $g)))
      (local.set $tly (f64x2.splat (f64.mul (f64.load offset=8 (local.get $g)) (local.get $dy))))
      (local.set $g (call $gradient_at (local.get $table) (local.get $gradient)
        (i32.add (local.get $right) (local.get $top))))
      (local.set $trx (v128.load64_splat (local.get $g)))
      (local.set $try (f64x2.splat (f64.mul (f64.load offset=8 (local.get $g)) (local.get $dy))))
      (local.set $g (call $gradient_at (local.get $table) (local.get $gradient)
        (i32.add (local.get $left) (local.get $bottom))))
      (local.set $blx (v128.load64_splat (local.get $g)))
      (local.set $bly (f64x2.splat (f64.mul (f64.load offset=8 (local.get $g)) (local.get $dy1))))
      (local.set $g (call $gradient_at (local.get $table) (local.get $gradient)
        (i32.add (local.get $right) (local.get $bottom))))
      (local.set $brx (v128.load64_splat (local.get $g)))
      (local.set $bry (f64x2.splat (f64.mul (f64.load offset=8 (local.get $g)) (local.get $dy1))))
      (loop $pixels
        (local.set $dx (v128.load (i32.add (local.get $x) (local.get $i))))
        (local.set $dx1 (f64x2.sub (local.get $dx) (f64x2.splat (f64.const 1))))
        (local.set $sx (v128.load (i32.add (local.get $weights) (local.get $i))))
        (local.set $a (call $mix
          (f64x2.add (f64x2.mul (local.get $tlx) (local.get $dx)) (local.get $tly))
          (f64x2.add (f64x2.mul (local.get $trx) (local.get $dx1)) (local.get $try)) (local.get $sx)))
        (local.set $b (call $mix
          (f64x2.add (f64x2.mul (local.get $blx) (local.get $dx)) (local.get $bly))
          (f64x2.add (f64x2.mul (local.get $brx) (local.get $dx1)) (local.get $bry)) (local.get $sx)))
        (local.set $value (call $mix (local.get $a) (local.get $b) (local.get $sy)))
        (local.set $addr (i32.add (local.get $row) (local.get $i)))
        (local.set $value (f64x2.add (v128.load (local.get $addr))
          (f64x2.mul (local.get $amp)
            (select (local.get $value) (f64x2.abs (local.get $value)) (local.get $fractal)))))
        ;; The final lane may straddle a cell boundary. Discard it in that case.
        (if (i32.eq (i32.add (local.get $i) (i32.const 8)) (local.get $end))
          (then
            (v128.store64_lane 0 (local.get $addr) (local.get $value))
            (local.set $i (local.get $end)))
          (else
            (v128.store (local.get $addr) (local.get $value))
            (local.set $i (i32.add (local.get $i) (i32.const 16)))
            (br_if $pixels (i32.lt_u (local.get $i) (local.get $end))))))
      (br_if $cells (i32.lt_u (local.get $i) (local.get $width8)))))

  ;; Scale and round in the same order as the scalar tail. Saturating
  ;; conversion maps NaN and negative samples to zero before the byte clamp.
  (func $channel_pair (param $addr i32) (param $fractal i32) (result v128)
    (local $v v128)
    (local.set $v (f64x2.mul (v128.load (local.get $addr)) (f64x2.splat (f64.const 255))))
    (if (local.get $fractal)
      (then (local.set $v (f64x2.add (local.get $v) (f64x2.splat (f64.const 255))))))
    (local.set $v (f64x2.add (local.get $v) (f64x2.splat (f64.const 0.5))))
    (if (local.get $fractal)
      (then (local.set $v (f64x2.mul (local.get $v) (f64x2.splat (f64.const 0.5))))))
    (i32x4.trunc_sat_f64x2_u_zero (local.get $v)))

  (func (export "perlinRows") (param $axis i32) (param $width i32) (param $height i32)
    (param $passes i32) (param $table i32) (param $channels i32) (param $grayscale i32) (param $fractal i32)
    (param $row i32)
    (local $width8 i32) (local $stride i32) (local $y i32) (local $base i32) (local $target i32)
    (local $ch i32) (local $gradient i32) (local $p i32) (local $amp f64)
    (local $i i32) (local $value f64) (local $color i32) (local $active i32)
    (local $pixels v128) (local $factor v128)
    (local.set $width8 (i32.shl (local.get $width) (i32.const 3)))
    (local.set $stride (i32.mul (i32.add (local.get $width) (local.get $height)) (i32.const 24)))
    (local.set $y (i32.add (local.get $axis) (i32.mul (local.get $width) (i32.const 24))))
    (loop $rows
      (local.set $gradient (i32.add (local.get $table) (i32.const 512)))
      (local.set $ch (i32.const 0))
      (loop $channels_loop
        (local.set $active (i32.and (local.get $channels) (i32.shl (i32.const 1) (local.get $ch))))
        (if (local.get $active)
          (then
            (memory.fill (local.get $row) (i32.const 0) (local.get $width8))
            (local.set $amp (f64.const 1))
            (local.set $p (i32.const 0))
            (block $done
              (br_if $done (i32.eqz (local.get $passes)))
              (loop $octaves
                (call $accumulate (i32.add (local.get $axis) (local.get $p))
                  (i32.add (local.get $y) (local.get $p)) (local.get $width8)
                  (local.get $table) (local.get $gradient) (local.get $row)
                  (f64x2.splat (local.get $amp)) (local.get $fractal))
                (local.set $amp (f64.mul (local.get $amp) (f64.const 0.5)))
                (local.set $p (i32.add (local.get $p) (local.get $stride)))
                (br_if $octaves (i32.lt_u (i32.add (local.get $axis) (local.get $p)) (local.get $table)))))
            (local.set $gradient (i32.add (local.get $gradient) (i32.const 4096)))))
        (local.set $color (select (i32.const 255) (i32.const 0) (i32.eq (local.get $ch) (i32.const 3))))
        (local.set $i (i32.const 0))
        ;; Assemble four RGBA pixels together. Channel zero replaces all
        ;; four words, so unselected channels never inherit old scratch data.
        (block $packed
          (block $tail
            (br_if $tail (i32.lt_u (local.get $width) (i32.const 4)))
            (local.set $factor (i32x4.splat
              (select (i32.const 0x10101)
                (i32.shl (i32.const 1) (i32.shl (local.get $ch) (i32.const 3)))
                (i32.and (local.get $grayscale) (i32.eqz (local.get $ch))))))
            (local.set $target (local.get $base))
            (loop $groups
              (local.set $pixels (i32x4.splat (local.get $color)))
              (if (local.get $active)
                (then
                  (local.set $pixels
                    (i32x4.min_u (i32x4.splat (i32.const 255))
                      (i8x16.shuffle 0 1 2 3 4 5 6 7 16 17 18 19 20 21 22 23
                        (call $channel_pair (i32.add (local.get $row) (local.get $i)) (local.get $fractal))
                        (call $channel_pair (i32.add (i32.add (local.get $row) (local.get $i)) (i32.const 16)) (local.get $fractal)))))))
              (local.set $pixels (i32x4.mul (local.get $pixels) (local.get $factor)))
              (if (local.get $ch)
                (then (local.set $pixels (v128.or (local.get $pixels) (v128.load (local.get $target))))))
              (v128.store (local.get $target) (local.get $pixels))
              (local.set $target (i32.add (local.get $target) (i32.const 16)))
              (local.set $i (i32.add (local.get $i) (i32.const 32)))
              (br_if $groups (i32.le_u (i32.add (local.get $i) (i32.const 32)) (local.get $width8))))
            (br_if $packed (i32.eq (local.get $i) (local.get $width8))))
          (local.set $target (i32.add (i32.add (local.get $base) (local.get $ch)) (i32.shr_u (local.get $i) (i32.const 1))))
          (loop $pack
            (if (local.get $active)
              (then
                (local.set $value (f64.mul (f64.load (i32.add (local.get $row) (local.get $i))) (f64.const 255)))
                (local.set $value (if (result f64) (local.get $fractal)
                  (then (f64.mul (f64.add (f64.add (local.get $value) (f64.const 255)) (f64.const 0.5)) (f64.const 0.5)))
                  (else (f64.add (local.get $value) (f64.const 0.5)))))
                (local.set $color (i32.trunc_sat_f64_u (f64.min (f64.const 255) (local.get $value))))))
            (if (i32.and (local.get $grayscale) (i32.eqz (local.get $ch)))
              (then (i32.store (local.get $target) (i32.mul (local.get $color) (i32.const 0x10101))))
              (else (i32.store8 (local.get $target) (local.get $color))))
            (local.set $target (i32.add (local.get $target) (i32.const 4)))
            (local.set $i (i32.add (local.get $i) (i32.const 8)))
            (br_if $pack (i32.lt_u (local.get $i) (local.get $width8)))))
        (local.set $ch (i32.add (local.get $ch) (select (i32.const 3) (i32.const 1) (local.get $grayscale))))
        (br_if $channels_loop (i32.lt_u (local.get $ch) (i32.const 4))))
      (local.set $base (i32.add (local.get $base) (i32.shl (local.get $width) (i32.const 2))))
      (local.set $y (i32.add (local.get $y) (i32.const 24)))
      (br_if $rows (local.tee $height (i32.sub (local.get $height) (i32.const 1)))))))
