// As `match(...)`, `select(...)` with no space calls a function named
// select, while `select {` still selects.
module main

fn select() int {
	return 99
}

struct Db {}

fn (d Db) select() int {
	return 7
}

fn main() {
	assert select() == 99
	println(select() + Db{}.select())
	ch := chan int{cap: 1}
	ch <- 5
	select {
		x := <-ch {
			println(x)
		}
	}
}

// { dg-do run }
// { dg-output "106(\r\n|\n|\r)5" }
