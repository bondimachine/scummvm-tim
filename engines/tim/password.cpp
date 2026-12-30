/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#include "common/util.h"

#include "tim/password.h"

namespace Tim {

/** The most a score can be, for it to go in a password. */
static const uint kMostScore = 0xfffff;
static const uint kScoreDigits = 5;
static const uint kCheckBase = 34;

/** The nought and the letter O look the same, so neither is used. */
static char toDigit(uint value) {
	if (value == 0)
		return 'Z';

	if (value < 10)
		return '0' + value;

	const char letter = 'A' + (value - 10);

	return letter == 'O' ? 'Y' : letter;
}

/** What goes after the password for a score: it, and a check on both. */
static Common::String scoreCode(const Common::String &password, uint score) {
	Common::String code;

	for (int shift = (kScoreDigits - 1) * 4; shift >= 0; shift -= 4)
		code += toDigit((score >> shift) & 0xf);

	uint sum = 0;

	for (uint i = 0; i < 3 && i < password.size(); i++)
		sum += (byte)password[i];

	Common::String check;
	uint32 value = score * sum;

	do {
		check.insertChar(toDigit(value % kCheckBase), 0);
		value /= kCheckBase;
	} while (value);

	return code + check;
}

Common::String addScore(const Common::String &password, uint score) {
	return password + "-" + scoreCode(password, MIN(score, kMostScore));
}

bool takeScore(Common::String &password, uint &score) {
	score = 0;

	const uint dash = password.findFirstOf('-');

	if (dash >= password.size())
		return true;

	const Common::String code = password.substr(dash + 1);

	password = password.substr(0, dash);

	if (code.size() <= kScoreDigits)
		return false;

	uint value = 0;

	for (uint i = 0; i < kScoreDigits; i++) {
		uint digit = 0;

		while (digit < 16 && toDigit(digit) != code[i])
			digit++;

		if (digit == 16)
			return false;

		value = value * 16 + digit;
	}

	if (scoreCode(password, value) != code)
		return false;

	score = value;
	return true;
}

} // End of namespace Tim
