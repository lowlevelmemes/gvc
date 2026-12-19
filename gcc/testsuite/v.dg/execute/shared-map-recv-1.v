// What a single read of a shared map gives, which locks the map by itself, is
// the receiver of methods and what fields are read of.
struct P {
	name string
	a    []int
}

fn (p P) twice() string {
	return p.name + p.name
}

fn main() {
	shared names := {
		'n': 'abc'
	}
	println(names['n'].to_upper())
	println(names['n'].len)
	shared ps := {
		'k': P{'zed', [3, 4]}
	}
	println(ps['k'].name.to_upper())
	println(ps['k'].twice())
	println(ps['k'].a.map(it * 2))
	println(ps['k'].a[1])
	println(ps['x'] or { P{'none', [9]} }.a)
	println(names.values()[0].to_upper())
	x := names['n'] + names['n'].repeat(2)
	println(x)
}

// { dg-output-file "shared-map-recv-1.out" }
