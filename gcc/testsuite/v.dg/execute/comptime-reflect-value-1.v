// The variables of $for loops over fields, values, methods and variants
// are values too, as with the official V compiler: a FieldData, an
// EnumData, a FunctionData and a VariantData of the builtin module.
module main

struct Point {
	x int @[json: 'X']
mut:
	y    ?string
	tags []string
	next &Point = unsafe { nil }
}

fn (p Point) norm(scale int, name string) f64 {
	return 0
}

enum Colour {
	red   @[json: 'R']
	green = 5
}

type Shape = Point | int

fn show(f FieldData) string {
	return '${f.name} pub=${f.is_pub} mut=${f.is_mut} attrs=${f.attrs} option=${f.is_option} array=${f.is_array} ind=${f.indirections} n=${f.attributes.len}'
}

fn main() {
	$for f in Point.fields {
		println(show(f))
	}
	mut fields := []FieldData{}
	$for f in Point.fields {
		fields << f
	}
	println(fields.map(it.name))
	println(fields[0].typ == typeof[int]().idx)
	$for v in Colour.values {
		e := v
		println('${e.name} ${e.value} ${e.attrs} ${e.attributes.len}')
	}
	$for m in Point.methods {
		fd := m
		println('${fd.name} ${fd.args.len} ${fd.attrs}')
		for p in fd.args {
			println(p.name)
		}
	}
	mut nv := 0
	$for v in Shape.variants {
		vd := v
		_ = vd.typ
		nv++
	}
	println(nv)
}

// { dg-do run }
// { dg-output-file "comptime-reflect-value-1.out" }
