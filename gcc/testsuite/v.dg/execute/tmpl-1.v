// $tmpl expands a text template as the official V compiler does.
struct User {
	name string
}

fn render(name string, age int, numbers []int) string {
	user := User{'Ann'}
	return $tmpl('tmpl-1.txt')
}

fn page(name string) string {
	return $tmpl('tmpl-1.html')
}

fn main() {
	print(render('Bob', 20, [3, 4]))
	print(render('Kid', 7, [5]))
	print(page('Eve'))
}

// { dg-do run }
// { dg-output-file "tmpl-1.out" }
