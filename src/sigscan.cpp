#include "sigscan.h"

#include <vector>

namespace {

struct Token
{
	unsigned char value;
	bool wildcard;
};

int hexValue(char c)
{
	if (c >= '0' && c <= '9') return c - '0';
	if (c >= 'a' && c <= 'f') return c - 'a' + 10;
	if (c >= 'A' && c <= 'F') return c - 'A' + 10;
	return -1;
}

bool parsePattern(const char* pattern, std::vector<Token>& out)
{
	while (*pattern)
	{
		while (*pattern == ' ')
			pattern++;
		if (!*pattern)
			break;

		if (*pattern == '?')
		{
			out.push_back({0, true});
			pattern++;
		}
		else
		{
			int hi = hexValue(pattern[0]);
			int lo = pattern[1] ? hexValue(pattern[1]) : -1;
			if (hi < 0 || lo < 0)
				return false;
			out.push_back({(unsigned char)((hi << 4) | lo), false});
			pattern += 2;
		}
	}
	return !out.empty();
}

} // namespace

uintptr_t scanPattern(uintptr_t start, size_t size, const char* pattern)
{
	std::vector<Token> tokens;
	if (!parsePattern(pattern, tokens))
		return 0;

	const unsigned char* base = (const unsigned char*)start;
	const size_t n = tokens.size();
	if (size < n)
		return 0;

	for (size_t i = 0; i <= size - n; i++)
	{
		size_t j = 0;
		for (; j < n; j++)
		{
			if (!tokens[j].wildcard && base[i + j] != tokens[j].value)
				break;
		}
		if (j == n)
			return start + i;
	}
	return 0;
}
