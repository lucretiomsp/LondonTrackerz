#pragma once

#include <algorithm>
#include <array>
#include <cctype>
#include <string>
#include <vector>

namespace lt
{

//==============================================================================
/** Fill expressions: a little text language that describes one cycle of steps, which
    PatternEditor repeats over the selected rows (one row per step).

    The syntax is Smalltalk's (as in Coypu): a literal receiving a unary message.

      #(k n) euclidean    Euclidean rhythm: k onsets spread as evenly as possible over
                          n steps, e.g. #(5 16) euclidean = x..x..x..x..x...  (C-3 hits)

      '...' asDirtNotes   A melody, Coypu's String>>asDirtNotes: comma separated entries,
                          e.g. '56 , 45 , ~ , 32*3 , 56/16 , ~*2' asDirtNotes
                            56      one step with note 56 (MIDI number 0-127)
                            c4 f#3  a note name: letter, accidental (# s b f ## x ss bb ff),
                                    octave (default 4); c4 = 60 as in Coypu
                            ~ or -  a rest (an empty row)
                            x*n     x repeated n times          (32*3 = 32 32 32)
                            x/n     x, then n-1 rests            (56/16 = 56 and 15 rests)
                          An entry may hold several space separated notes ("0 3 7"),
                          and * or / then applies to all of them, like in Coypu.
                          The quotes and the message can be left out: 56, 45, ~, 32*3

    Spaces are free inside the literals and around the message ("#( 5 16 ) euclidean").
    A message the receiver doesn't know answers Smalltalk-style: "doesNotUnderstand: #foo".

    Pure std C++ (no JUCE) so it can be tested on its own.
*/
namespace FillExpression
{
    constexpr int rest = -1;        // a step with no note
    constexpr int defaultNote = 60; // C-3 in the tracker, the note of a Euclidean hit

    struct Result
    {
        std::vector<int> notes;     // one cycle: a MIDI note per step, or rest; empty on error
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

    namespace detail
    {
        inline std::string trim (const std::string& s)
        {
            size_t from = 0, to = s.size();
            while (from < to && std::isspace (static_cast<unsigned char> (s[from])))    ++from;
            while (to > from && std::isspace (static_cast<unsigned char> (s[to - 1])))  --to;
            return s.substr (from, to - from);
        }

        inline std::vector<std::string> split (const std::string& s, char separator)
        {
            std::vector<std::string> parts (1);

            for (auto c : s)
            {
                if (c == separator)  parts.emplace_back();
                else                 parts.back() += c;
            }

            return parts;
        }

        inline std::vector<std::string> words (const std::string& s)
        {
            std::vector<std::string> out;

            for (auto& w : split (s, ' '))
            {
                auto t = trim (w);
                if (! t.empty())
                    out.push_back (std::move (t));
            }

            return out;
        }

        inline bool isNumber (const std::string& s)
        {
            return ! s.empty() && std::all_of (s.begin(), s.end(), [] (char c) { return std::isdigit (static_cast<unsigned char> (c)) != 0; });
        }

        /** One note or rest of a dirt-notes string: "~", "-", "60", "c4", "f#3", "Bb2", "cs5".
            Returns false with an error for anything else. */
        inline bool parseDirtNote (const std::string& word, int& note, std::string& error)
        {
            if (word == "~" || word == "-")
            {
                note = rest;
                return true;
            }

            if (isNumber (word))
            {
                if (word.size() > 3 || std::stoi (word) > 127)
                {
                    error = "Note " + word + " is out of range 0-127";
                    return false;
                }

                note = std::stoi (word);
                return true;
            }

            // A note name, as Coypu's String>>asMidiNote: letter, accidental, octave (default 4)
            std::string w;
            for (auto c : word)
                w += static_cast<char> (std::tolower (static_cast<unsigned char> (c)));

            constexpr std::array<int, 7> semitones { 9, 11, 0, 2, 4, 5, 7 };   // a b c d e f g

            if (w[0] < 'a' || w[0] > 'g')
            {
                error = "Unknown note '" + word + "' - use 0-127, a name like c4 / f#3, or ~";
                return false;
            }

            size_t digits = w.size();
            while (digits > 1 && std::isdigit (static_cast<unsigned char> (w[digits - 1])))  --digits;

            const auto accidental = w.substr (1, digits - 1);
            const auto octaveText = w.substr (digits);

            int acc = 0;
            if      (accidental.empty())                                                     acc = 0;
            else if (accidental == "#"  || accidental == "s")                                acc = 1;
            else if (accidental == "b"  || accidental == "f")                                acc = -1;
            else if (accidental == "##" || accidental == "x" || accidental == "ss")         acc = 2;
            else if (accidental == "bb" || accidental == "ff")                               acc = -2;
            else
            {
                error = "Unknown note '" + word + "' - accidentals are # s b f ## x ss bb ff";
                return false;
            }

            if (octaveText.size() > 2)
            {
                error = "Octave too big in '" + word + "'";
                return false;
            }

            const int octave = octaveText.empty() ? 4 : std::stoi (octaveText);
            note = std::clamp ((octave + 1) * 12 + semitones[static_cast<size_t> (w[0] - 'a')] + acc, 0, 127);
            return true;
        }
    }

    /** Coypu's String>>asDirtNotes, the receiver without its quotes: one cycle of notes/rests. */
    inline Result parseDirtNotes (const std::string& text, int maxSteps = 256)
    {
        Result result;
        const std::string example = "e.g. '56 , 45 , ~ , 32*3 , 56/16' asDirtNotes";
        auto fail = [&] (const std::string& message) { result.error = message; result.notes.clear(); return result; };

        if (detail::trim (text).empty())
            return fail ("Type some notes, " + example);

        for (auto& rawEntry : detail::split (text, ','))
        {
            const auto entry = detail::trim (rawEntry);

            if (entry.empty())
                return fail ("Empty entry between commas - " + example);

            // x*n repeats x n times; x/n is x then n-1 rests (Coypu's String>>* and String>>/)
            const auto star = entry.find ('*'), slash = entry.find ('/');
            const auto op = std::min (star, slash);
            std::string body = entry;
            int count = 1;

            if (op != std::string::npos)
            {
                if (entry.find_first_of ("*/", op + 1) != std::string::npos)
                    return fail ("Use one * or / per entry: '" + entry + "'");

                body = entry.substr (0, op);
                const auto countText = detail::trim (entry.substr (op + 1));

                if (! detail::isNumber (countText) || countText.size() > 4)
                    return fail (std::string ("Expected a number after '") + entry[op] + "' in '" + entry + "'");

                count = std::stoi (countText);

                if (count < 1 || count > maxSteps)
                    return fail ("Count must be 1-" + std::to_string (maxSteps) + " in '" + entry + "'");
            }

            const auto words = detail::words (body);

            if (words.empty())
                return fail ("Missing note before '" + entry.substr (op) + "'");

            std::vector<int> notes;

            for (auto& w : words)
            {
                int note = rest;
                std::string error;

                if (! detail::parseDirtNote (w, note, error))
                    return fail (error);

                notes.push_back (note);
            }

            if (op == star)
                for (int i = 0; i < count; ++i)
                    result.notes.insert (result.notes.end(), notes.begin(), notes.end());
            else
            {
                result.notes.insert (result.notes.end(), notes.begin(), notes.end());
                result.notes.insert (result.notes.end(), static_cast<size_t> (count - 1), rest);
            }

            if (static_cast<int> (result.notes.size()) > maxSteps)
                return fail ("Too many steps - at most " + std::to_string (maxSteps));
        }

        return result;
    }

    /** Parses an expression into one cycle of steps. maxSteps bounds its length. */
    inline Result parse (const std::string& text, int maxSteps = 256)
    {
        Result result;
        const std::string example = "e.g. #(5 16) euclidean";
        const std::string s = text;
        size_t i = 0;

        auto skipSpaces = [&] { while (i < s.size() && std::isspace (static_cast<unsigned char> (s[i]))) ++i; };
        auto fail = [&] (const std::string& message) { result.error = message; return result; };

        auto readSelector = [&]
        {
            skipSpaces();
            const size_t from = i;
            while (i < s.size() && (std::isalnum (static_cast<unsigned char> (s[i])) || s[i] == '_'))  ++i;
            auto selector = s.substr (from, i - from);
            skipSpaces();
            return selector;
        };

        skipSpaces();

        if (i >= s.size())
            return fail ("Type an expression, " + example);

        // --- a string literal receiving asDirtNotes:  '56 , 45 , ~' asDirtNotes
        if (s[i] == '\'')
        {
            const auto close = s.find ('\'', i + 1);

            if (close == std::string::npos)
                return fail ("Missing closing quote - e.g. '56 , ~ , 32*3' asDirtNotes");

            const auto literal = s.substr (i + 1, close - i - 1);
            i = close + 1;
            const auto selector = readSelector();

            if (selector.empty())
                return fail (i < s.size() ? std::string ("Unexpected '") + s[i] + "' after the string"
                                          : "Send the string a message, e.g. '56 , ~ , 32*3' asDirtNotes");

            if (i < s.size())
                return fail (std::string ("Unexpected '") + s[i] + "' after #" + selector);

            if (selector == "asDirtNotes")
                return parseDirtNotes (literal, maxSteps);

            return fail ("doesNotUnderstand: #" + selector + " - try '56 , ~ , 32*3' asDirtNotes");
        }

        // --- no literal at all: the dirt notes themselves, quotes and message left out
        if (s.compare (i, 2, "#(") != 0)
            return parseDirtNotes (s, maxSteps);

        // --- a literal array of integers  #( 5 16 )  receiving euclidean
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

        const auto selector = readSelector();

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

            for (const bool onset : euclidean (k, n))
                result.notes.push_back (onset ? defaultNote : rest);

            return result;
        }

        return fail ("doesNotUnderstand: #" + selector + " - try " + example.substr (5));
    }
}

} // namespace lt
