#pragma once

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

namespace lt
{

//==============================================================================
/** Fill expressions: a little text language that describes one cycle of onsets, which
    PatternEditor repeats over the selected rows (one row per step).

    Supported so far:
      #(k n)     Euclidean rhythm: k onsets spread as evenly as possible over n steps,
                 e.g. #(5 16). Exactly this form: two integers separated by spaces.

    Pure std C++ (no JUCE) so it can be tested on its own.
*/
namespace FillExpression
{
    struct Result
    {
        std::vector<bool> onsets;   // one cycle; empty on error
        std::string error;          // empty on success
        bool ok() const noexcept    { return error.empty(); }
    };

    /** Bjorklund's algorithm, in the form Tidal / Strudel use, so the patterns match theirs:
        E(3,8) = x..x..x.   E(5,16) = x..x..x..x..x...  (always starts with an onset). */
    inline std::vector<bool> euclidean (int onsets, int steps, int rotation = 0)
    {
        std::vector<bool> out;

        if (steps <= 0)
            return out;

        onsets = std::clamp (onsets, 0, steps);

        std::vector<std::vector<bool>> a (onsets, std::vector<bool> { true });
        std::vector<std::vector<bool>> b (steps - onsets, std::vector<bool> { false });

        while (std::min (a.size(), b.size()) > 1)
        {
            const auto m = std::min (a.size(), b.size());
            std::vector<std::vector<bool>> paired, remainder;

            for (size_t i = 0; i < m; ++i)
            {
                auto seq = a[i];
                seq.insert (seq.end(), b[i].begin(), b[i].end());
                paired.push_back (std::move (seq));
            }

            const auto& longer = a.size() > m ? a : b;
            remainder.assign (longer.begin() + (long) m, longer.end());

            a = std::move (paired);
            b = std::move (remainder);
        }

        for (auto& s : a)  out.insert (out.end(), s.begin(), s.end());
        for (auto& s : b)  out.insert (out.end(), s.begin(), s.end());

        if (! out.empty() && rotation != 0)
        {
            const int n = (int) out.size();
            const int r = ((rotation % n) + n) % n;
            std::rotate (out.begin(), out.begin() + r, out.end());
        }

        return out;
    }

    /** Parses an expression into one cycle of onsets. maxSteps bounds n.
        Euclidean is exactly  #(int int)  - spaces are allowed only between the two numbers
        and around the whole expression. */
    inline Result parse (const std::string& text, int maxSteps = 256)
    {
        Result result;
        const char* syntax = "Euclidean is #(onsets steps), e.g. #(5 16)";

        size_t b = 0, e = text.size();
        while (b < e && std::isspace ((unsigned char) text[b]))      ++b;
        while (e > b && std::isspace ((unsigned char) text[e - 1]))  --e;
        const std::string s = text.substr (b, e - b);

        if (s.empty())
        {
            result.error = "Type an expression, e.g. #(5 16)";
            return result;
        }

        if (s[0] != '#')
        {
            result.error = std::string ("Unknown expression - ") + syntax;
            return result;
        }

        // #(  int  <spaces>  int  )
        size_t i = 1;

        auto readInt = [&] (int& value)
        {
            const size_t from = i;
            while (i < s.size() && std::isdigit ((unsigned char) s[i]))  ++i;

            if (i == from || i - from > 4)
                return false;

            value = std::stoi (s.substr (from, i - from));
            return true;
        };

        int k = 0, n = 0;
        bool ok = i < s.size() && s[i++] == '(' && readInt (k);

        if (ok)
        {
            const size_t gap = i;
            while (i < s.size() && s[i] == ' ')  ++i;
            ok = i > gap && readInt (n) && i + 1 == s.size() && s[i] == ')';
        }

        if (! ok)
            result.error = syntax;
        else if (n < 1 || n > maxSteps)
            result.error = "Steps must be 1-" + std::to_string (maxSteps);
        else if (k > n)
            result.error = "Onsets must be 0-" + std::to_string (n);
        else
            result.onsets = euclidean (k, n);

        return result;
    }
}

} // namespace lt
