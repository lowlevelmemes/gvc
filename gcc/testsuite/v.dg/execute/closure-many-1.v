// { dg-do run }
// Many closures, more than one block of their code holds, whose
// environments the garbage collector must keep alive.

fn make(i int) fn (int) string {
	s := 'value ${i}'
	return fn [s, i] (x int) string {
		return '${s}+${x}=${i + x}'
	}
}

fn main() {
	mut fs := []fn (int) string{}
	for i in 0 .. 5000 {
		fs << make(i)
	}
	// Garbage, and collections, that would free unreachable environments.
	for round in 0 .. 20 {
		mut junk := []string{}
		for j in 0 .. 2000 {
			junk << 'junk ${round} ${j}'
		}
		gc_collect()
	}
	mut bad := 0
	for i, f in fs {
		if f(1) != 'value ${i}+1=${i + 1}' {
			bad++
		}
	}
	println('${fs.len} closures, ${bad} wrong')
	println(fs[4999](7))
}

// { dg-output-file "closure-many-1.out" }
