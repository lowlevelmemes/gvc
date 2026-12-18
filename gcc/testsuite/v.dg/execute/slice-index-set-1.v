// { dg-output-file "slice-index-set-1.out" }
// Overloaded `[]=` taking `[]SliceIndex`, also in compound assignments.
struct Tensor {
mut:
	last_set       int
	last_signature int
}

fn signature(parts []SliceIndex) int {
	mut total := 0
	for part in parts {
		if part.is_range {
			total += 100
			if part.has_low {
				total += part.low * 10
			}
			if part.has_high {
				total += part.high
			}
		} else {
			total += part.value
		}
	}
	return total
}

fn (t Tensor) [] (parts []SliceIndex) int {
	return signature(parts)
}

fn (mut t Tensor) []= (parts []SliceIndex, value int) {
	t.last_signature = signature(parts)
	t.last_set = value
}

fn main() {
	mut tensor := Tensor{}
	println(tensor[1, 2])
	println(tensor[1..3, .., 4..])
	tensor[2, ..3] = 7
	println('${tensor.last_signature} ${tensor.last_set}')
	tensor[1, 3..] += 1
	println('${tensor.last_signature} ${tensor.last_set}')
}
