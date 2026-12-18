module reader

import owner
import strings

pub fn read() string {
	return strings.repeat(`x`, owner.count())
}
