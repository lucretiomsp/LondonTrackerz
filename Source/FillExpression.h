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

    The syntax is Smalltalk's: a literal array receiving a unary message.

      #(k n) euclidean    Euclidean rhythm: k onsets spread as evenly as possible over
                          n steps, e.g. #(5 16) euclidean = x..x..x..x..x...

    Spaces are free inside the array and around the message ("#( 5 16 ) euclidean").
    A message the receiver doesn't know answers Smalltalk-style: "doesNotUnderstand: #foo".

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

        std::vector<std::vector<bool>> a (static_cast<size_t> (onsets), std::vector<bool> { true });
        std::vector<std::vector<bool>> b (static_cast<size_t> (steps - onsets), std::vector<bool> { false });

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
            remainder.assign (longer.begin() + static_cast<long> (m), longer.end());

            a = std::move (paired);
            b = std::move (remainder);
        }

        for (auto& s : a)  out.insert (out.end(), s.begin(), s.end());
        for (auto& s : b)  out.insert (out.end(), s.begin(), s.end());

        if (! out.empty() && rotation != 0)
        {
            const int n = static_cast<int> (out.size());
            const int r = ((rotation % n) + n) % n;
            std::rotate (out.begin(), out.begin() + r, out.end());
        }

        return out;
    }

    /** Parses an expression into one cycle of onsets. maxSteps bounds n. */
    inline Result parse (const std::string& text, int maxSteps = 256)
    {
        Result result;
        const std::string example = "e.g. #(5 16) euclidean";
        const std::string s = text;
        size_t i = 0;

        auto skipSpaces = [&] { while (i < s.size() && std::isspace (static_cast<unsigned char> (s[i]))) ++i; };
        auto fail = [&] (const std::string& message) { result.error = message; return result; };

        // --- receiver: a literal array of integers  #( 5 16 )
        skipSpaces();

        if (i >= s.size())
            return fail ("Type an expression, " + example);

        if (s.compare (i, 2, "#(") != 0)
            return fail ("Start with a literal array, " + example);

        i += 2;
        std::vector<int> array;

        for (;;)
        {
            skipSpaces();

            if (i >= s.size())
                return fail ("Missing ')' - " + example);

            if (s[i] == ')')
            {
                ++i;
                break;
            }

            const size_t from = i;
            while (i < s.size() && std::isdigit (static_cast<unsigned char> (s[i])))  ++i;

            if (i == from)
                return fail (std::string ("Unexpected '") + s[from] + "' in the array - " + example);

            if (i - from > 4)
                return fail ("Number too big in the array");

            array.push_back (std::stoi (s.substr (from, i - from)));
        }

        // --- the unary message:  euclidean
        skipSpaces();
        const size_t from = i;
        while (i < s.size() && (std::isalnum (static_cast<unsigned char> (s[i])) || s[i] == '_'))  ++i;
        const std::string selector = s.substr (from, i - from);
        skipSpaces();

        if (selector.empty())
            return fail (i < s.size() ? std::string ("Unexpected '") + s[i] + "' - " + example
                                      : "Send the array a message, " + example);

        if (i < s.size())
            return fail (std::string ("Unexpected '") + s[i] + "' after #" + selector);

        if (selector == "euclidean")
        {
            if (array.size() != 2)
                return fail ("euclidean wants #(onsets steps), " + example);

            const int k = array[0], n = array[1];

            if (n < 1 || n > maxSteps)
                return fail ("Steps must be 1-" + std::to_string (maxSteps));

            if (k > n)
                return fail ("Onsets must be 0-" + std::to_string (n));

            result.onsets = euclidean (k, n);
            return result;
        }

        return fail ("doesNotUnderstand: #" + selector + " - try " + example.substr (5));
    }
}

} // namespace lt
