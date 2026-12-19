// { dg-do run }
// { dg-options "-fv-strictly-conforming" }
// An operator that deletes from the second of the maps that are compared.
struct M {
	v int
}

__global (
	left  map[string][]M
	right map[string][]M
	lv    map[string]M
	rv    map[string]M
	del   string
)

fn (a M) == (b M) bool {
	right.delete(del)
	rv.delete(del)
	return a.v == b.v
}

fn main() {
	del = 'k'
	left = {
		'k': [M{1}]
	}
	right = {
		'k': [M{1}]
	}
	println(left == right)
	lv = {
		'k': M{1}
	}
	rv = {
		'k': M{1}
	}
	println(lv == rv)
}

// { dg-output-file "strict-map-eq-1.out" }
