// The values of the enums and the static methods of the types of another
// module are named with the module: mod.Enum.value, mod.Type.method(), and
// such a value takes method calls: mod.Enum.value.method().
module main

import qualenum

fn main() {
	mut c := qualenum.Color.red
	if c == qualenum.Color.red {
		c = qualenum.Color.green
	}
	p := qualenum.Point.origin()
	println('${int(c)} ${p.x} ${qualenum.Color.green.twice()}')
}
