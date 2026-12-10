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
          (local.set $pixel
            (i32.load (i32.add (local.get $source) (i32.shl
              (i32.add (local.get $sx) (i32.mul (local.get $sy) (local.get $source_width))) (i32.const 2))))))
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

  (func $mix (param $a f64) (param $b f64) (param $ratio f64) (result f64)
    (f64.add (local.get $a) (f64.mul (f64.sub (local.get $b) (local.get $a)) (local.get $ratio))))

  (func $noise_dot_pair (param $first v128) (param $second v128) (param $dx v128) (param $dy f64) (result v128)
    (f64x2.add
      (f64x2.mul (local.get $dx)
        (i8x16.shuffle 0 1 2 3 4 5 6 7 16 17 18 19 20 21 22 23 (local.get $first) (local.get $second)))
      (f64x2.mul (f64x2.splat (local.get $dy))
        (i8x16.shuffle 8 9 10 11 12 13 14 15 24 25 26 27 28 29 30 31 (local.get $first) (local.get $second)))))

  (func $noise_gradient (param $table i32) (param $gradient i32) (param $index i32) (result v128)
    (v128.load (i32.add (local.get $gradient)
      (i32.shl (i32.load8_u (i32.add (local.get $table) (local.get $index))) (i32.const 4)))))

  ;; An axis entry stores two lattice indices, a fraction, and its interpolation weight.
  (func $noise_cell (param $x i32) (param $y i32) (param $table i32) (param $gradient i32) (result f64)
    (local $left i32) (local $right i32) (local $top i32) (local $bottom i32)
    (local $dx v128) (local $a v128) (local $b v128)
    (local $dy f64) (local $fraction f64) (local $weight f64)
    (local.set $left (i32.load (local.get $x)))
    (local.set $right (i32.load offset=4 (local.get $x)))
    (local.set $top (i32.load (local.get $y)))
    (local.set $bottom (i32.load offset=4 (local.get $y)))
    (local.set $fraction (f64.load offset=8 (local.get $x)))
    (local.set $dx (f64x2.replace_lane 1 (f64x2.splat (local.get $fraction)) (f64.sub (local.get $fraction) (f64.const 1))))
    (local.set $dy (f64.load offset=8 (local.get $y)))
    (local.set $weight (f64.load offset=16 (local.get $x)))
    (local.set $a (call $noise_dot_pair
      (call $noise_gradient (local.get $table) (local.get $gradient) (i32.add (local.get $left) (local.get $top)))
      (call $noise_gradient (local.get $table) (local.get $gradient) (i32.add (local.get $right) (local.get $top)))
      (local.get $dx) (local.get $dy)))
    (local.set $b (call $noise_dot_pair
      (call $noise_gradient (local.get $table) (local.get $gradient) (i32.add (local.get $left) (local.get $bottom)))
      (call $noise_gradient (local.get $table) (local.get $gradient) (i32.add (local.get $right) (local.get $bottom)))
      (local.get $dx) (f64.sub (local.get $dy) (f64.const 1))))
    (call $mix
      (call $mix (f64x2.extract_lane 0 (local.get $a)) (f64x2.extract_lane 1 (local.get $a)) (local.get $weight))
      (call $mix (f64x2.extract_lane 0 (local.get $b)) (f64x2.extract_lane 1 (local.get $b)) (local.get $weight))
      (f64.load offset=16 (local.get $y))))

  (func $noise_channel (param $x i32) (param $y i32) (param $stride i32) (param $passes i32)
    (param $table i32) (param $channel i32) (param $fractal i32) (result i32)
    (local $value f64) (local $sample f64) (local $amplitude f64) (local $gradient i32)
    (local.set $gradient (i32.add (i32.add (local.get $table) (i32.const 512))
      (i32.shl (local.get $channel) (i32.const 12))))
    (local.set $amplitude (f64.const 1))
    (block $done
      (br_if $done (i32.eqz (local.get $passes)))
      (loop $octaves
        (local.set $sample (call $noise_cell (local.get $x) (local.get $y) (local.get $table) (local.get $gradient)))
        (local.set $value (f64.add (local.get $value) (f64.mul (local.get $amplitude)
          (select (local.get $sample) (f64.abs (local.get $sample)) (local.get $fractal)))))
        (local.set $amplitude (f64.mul (local.get $amplitude) (f64.const 0.5)))
        (local.set $x (i32.add (local.get $x) (local.get $stride)))
        (local.set $y (i32.add (local.get $y) (local.get $stride)))
        (local.set $passes (i32.sub (local.get $passes) (i32.const 1)))
        (br_if $octaves (local.get $passes))))
    (local.set $value (f64.mul (local.get $value) (f64.const 255)))
    (local.set $value (if (result f64) (local.get $fractal)
      (then (f64.mul (f64.add (f64.add (local.get $value) (f64.const 255)) (f64.const 0.5)) (f64.const 0.5)))
      (else (f64.add (local.get $value) (f64.const 0.5)))))
    (i32.trunc_sat_f64_u (f64.min (f64.const 255) (local.get $value))))

  (func (export "perlin") (param $axis i32) (param $width i32) (param $height i32)
    (param $passes i32) (param $table i32) (param $channels i32) (param $grayscale i32) (param $fractal i32)
    (local $out i32) (local $column i32) (local $row i32) (local $line_end i32) (local $last_row i32)
    (local $stride i32) (local $channel i32) (local $value i32) (local $alpha i32) (local $gradient i32)
    (local.set $line_end (i32.add (local.get $axis) (i32.mul (local.get $width) (i32.const 24))))
    (local.set $stride (i32.mul (i32.add (local.get $width) (local.get $height)) (i32.const 24)))
    (local.set $last_row (i32.add (local.get $axis) (local.get $stride)))
    (local.set $row (local.get $line_end))
    (loop $rows
      (local.set $column (local.get $axis))
      (loop $cols
        (if (local.get $grayscale)
          (then
            (local.set $value (call $noise_channel (local.get $column) (local.get $row) (local.get $stride)
              (local.get $passes) (local.get $table) (i32.const 0) (local.get $fractal)))
            (local.set $alpha (i32.const 255))
            (if (i32.and (local.get $channels) (i32.const 8))
              (then (local.set $alpha (call $noise_channel (local.get $column) (local.get $row) (local.get $stride)
                (local.get $passes) (local.get $table) (i32.const 1) (local.get $fractal)))))
            (i32.store (local.get $out)
              (i32.or (i32.mul (local.get $value) (i32.const 0x00010101)) (i32.shl (local.get $alpha) (i32.const 24))))
            (local.set $out (i32.add (local.get $out) (i32.const 4))))
          (else
            (local.set $gradient (i32.const 0))
            (local.set $channel (i32.const 0))
            (loop $rgba
              (local.set $value (select (i32.const 255) (i32.const 0) (i32.eq (local.get $channel) (i32.const 3))))
              (if (i32.and (local.get $channels) (i32.shl (i32.const 1) (local.get $channel)))
                (then
                  (local.set $value (call $noise_channel (local.get $column) (local.get $row) (local.get $stride)
                    (local.get $passes) (local.get $table) (local.get $gradient) (local.get $fractal)))
                  (local.set $gradient (i32.add (local.get $gradient) (i32.const 1)))))
              (i32.store8 (local.get $out) (local.get $value))
              (local.set $out (i32.add (local.get $out) (i32.const 1)))
              (local.set $channel (i32.add (local.get $channel) (i32.const 1)))
              (br_if $rgba (i32.lt_u (local.get $channel) (i32.const 4))))))
        (local.set $column (i32.add (local.get $column) (i32.const 24)))
        (br_if $cols (i32.lt_u (local.get $column) (local.get $line_end))))
      (local.set $row (i32.add (local.get $row) (i32.const 24)))
      (br_if $rows (i32.lt_u (local.get $row) (local.get $last_row))))))
