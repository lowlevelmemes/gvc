// Static slices of strings known at compile time are known at compile
// time too, as V's documentation has it.
const route = '/users/:id/posts'

fn main() {
	path := route
	suffix := path[7..].all_after('/')
	static_slice := path[7..10]
	head := route[0..6]
	$if suffix == 'posts' && static_slice == ':id' && path[7..10].starts_with(':') {
		println('matched ${suffix} ${static_slice}')
	} $else {
		println('no match')
	}
	$if head == '/users' {
		println(head)
	}
}

// { dg-output-file "comptime-str-slice-1.out" }
