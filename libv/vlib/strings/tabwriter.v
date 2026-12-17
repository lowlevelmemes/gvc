// Copyright (C) 2026 Free Software Foundation, Inc.
// This file is part of the GNU V run-time library (libv), under the GPLv3
// with the GCC Runtime Library Exception, version 3.1.
module strings

// TabWriter lays out rows of cells in columns as wide as their widest
// cell, counted in runes.
pub struct TabWriter {
pub mut:
	min_width int // The least width of a column.
	padding   int = 1 // Spaces after each column but the last.
mut:
	rows [][]string
}

// write_row adds a row of cells.
pub fn (mut w TabWriter) write_row(cols []string) {
	w.rows << cols.clone()
}

// reset removes all the rows.
pub fn (mut w TabWriter) reset() {
	w.rows = [][]string{}
}

// render returns the rows, one per line, with each cell but those of the
// last column padded with spaces to the width of its column and
// `padding` more.
pub fn (w TabWriter) render() string {
	if w.rows.len == 0 {
		return ''
	}
	padding := if w.padding > 0 { w.padding } else { 0 }
	mut ncols := 0
	for row in w.rows {
		if row.len > ncols {
			ncols = row.len
		}
	}
	mut widths := []int{len: ncols, init: w.min_width}
	for row in w.rows {
		for c, cell in row {
			n := cell.runes().len
			if n > widths[c] {
				widths[c] = n
			}
		}
	}
	for c in 0 .. ncols - 1 {
		if padding > max_int - widths[c] {
			panic('strings.TabWriter: column width overflow')
		}
	}
	mut b := new_builder(64)
	for r, row in w.rows {
		if r > 0 {
			b.write_u8(`\n`)
		}
		for c in 0 .. ncols {
			cell := if c < row.len { row[c] } else { '' }
			b.write_string(cell)
			if c < ncols - 1 {
				b.write_string(repeat(` `, widths[c] - cell.runes().len + padding))
			}
		}
	}
	return b.str()
}
