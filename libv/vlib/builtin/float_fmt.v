// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the
// GPL version 3 with the GCC Runtime Library Exception.
module builtin

fn C.__v_float_sci(f f64, n_digit int, is_f32 i32) string
fn C.__v_float_sci_to_decimal(s string) string

// The floating point helpers are left out with -Dnofloat.
$if !nofloat ? {
	// strg returns `x` like printf's %g, as the official builtin module
	// does: in decimal notation, with .0 after an integer, between 0.0001
	// and 1e6, and in scientific notation elsewhere.
	pub fn (x f64) strg() string {
		if x == 0 {
			return '0.0'
		}
		a := f64_abs(x)
		if a >= 0.0001 && a < 1.0e6 {
			return C.__v_float_sci_to_decimal(C.__v_float_sci(x, 18, 0))
		}
		return C.__v_float_sci(x, 17, 0)
	}

	// strsci returns `x` in scientific notation with at most `digit_num`
	// digits after the point, 1 to 17.
	pub fn (x f64) strsci(digit_num int) string {
		n := if digit_num < 1 {
			1
		} else if digit_num > 17 {
			17
		} else {
			digit_num
		}
		return C.__v_float_sci(x, n, 0)
	}

	// strlong returns `x` in decimal notation.
	pub fn (x f64) strlong() string {
		return C.__v_float_sci_to_decimal(C.__v_float_sci(x, 18, 0))
	}

	// strg returns `x` like printf's %g, see f64.strg.
	pub fn (x f32) strg() string {
		if x == 0 {
			return '0.0'
		}
		a := f32_abs(x)
		if a >= 0.0001 && a < 1.0e6 {
			return C.__v_float_sci_to_decimal(C.__v_float_sci(f64(x), 8, 1))
		}
		return C.__v_float_sci(f64(x), 8, 1)
	}

	// strsci returns `x` in scientific notation with at most `digit_num`
	// digits after the point, 1 to 8.
	pub fn (x f32) strsci(digit_num int) string {
		n := if digit_num < 1 {
			1
		} else if digit_num > 8 {
			8
		} else {
			digit_num
		}
		return C.__v_float_sci(f64(x), n, 1)
	}

	// strlong returns `x` in decimal notation.
	pub fn (x f32) strlong() string {
		return C.__v_float_sci_to_decimal(C.__v_float_sci(f64(x), 8, 1))
	}
}
