// A command that was not started, or is closed, has no output.
// { dg-do run }
// { dg-options "-Wno-deprecated" }

import os

fn main() {
	mut c := os.Command{
		path: 'echo x'
	}
	assert c.read_line() == ''
	assert c.eof
	c.close() or {}
	c.close() or {}
}
