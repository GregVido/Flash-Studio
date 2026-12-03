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
      (br_if $pixels (i32.lt_u (local.get $at) (local.get $end))))))
