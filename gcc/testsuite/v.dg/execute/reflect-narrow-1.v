// As with the official compiler, a field of a reflection loop compared
// with none, `obj.$(field.name) != none`, is narrowed to its payload.
struct Cfg {
mut:
	name  string
	port  ?int
	ratio ?f64
	tags  ?[]string
}

fn show[T](mut cfg T) T {
	$for field in T.fields {
		$if field.is_option {
			if cfg.$(field.name) != none {
				v := cfg.$(field.name)?.str()
				println('${field.name}: ${v}')
			} else {
				println('${field.name}: none')
			}
			cfg.$(field.name) = none
		}
	}
	return cfg
}

fn main() {
	mut c := Cfg{
		name:  'x'
		port:  80
		tags:  ['a', 'b']
	}
	r := show(mut c)
	println(r.port == none)
	println(r.tags == none)
}

// { dg-output-file "reflect-narrow-1.out" }
