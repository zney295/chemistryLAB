#pragma once
#include <string>
#include <string_view>

namespace LabTypography
{
constexpr std::string Format(std::string_view s)
{
    constexpr const char* Sub[] = {"₀","₁","₂","₃","₄","₅","₆","₇","₈","₉"};
    constexpr const char* Sup[] = {"⁰","¹","²","³","⁴","⁵","⁶","⁷","⁸","⁹"};
    std::string out;
    bool formula = false;
    auto digit = [](char c){ return c >= '0' && c <= '9'; };
    for (size_t i=0; i<s.size();)
    {
        if (s.substr(i,3)=="<->" || s.substr(i,3)=="<=>")
        {
            out+="⇌"; i+=3; formula=false; continue;
        }
        if (s.substr(i,2)=="->" || s.substr(i,2)=="=>")
        {
            out+="→"; i+=2; formula=false; continue;
        }
        bool phase = false;
        for (auto tag : {std::string_view("(aq)"), std::string_view("(s)"),
                         std::string_view("(g)"), std::string_view("(l)")})
        {
            if (s.substr(i,tag.size())==tag)
            {
                out+="<phase>"; out+=tag; out+="</>"; i+=tag.size(); phase=true; break;
            }
        }
        if (phase) continue;
        char c = s[i++];
        if (c=='^')
        {
            bool braces = i<s.size() && s[i]=='{';
            if (braces) ++i;
            while (i<s.size() && digit(s[i])) out+=Sup[s[i++]-'0'];
            if (i<s.size() && (s[i]=='+' || s[i]=='-')) out+=s[i++]=='+'?"⁺":"⁻";
            if (braces && i<s.size() && s[i]=='}') ++i;
        }
        else if (formula && c=='(' && i+2<s.size() && digit(s[i]) &&
                 (s[i+1]=='-' || s[i+1]=='+') && s[i+2]==')')
        {
            out+=Sup[s[i]-'0']; out+=s[i+1]=='+'?"⁺":"⁻"; i+=3;
        }
        else if (digit(c) && formula)
        {
            // Native output uses Cu2+, [Cu(NH3)4]2+ but NH4+ and NO3-.
            const char prev = s[i-2];
            const bool charge = i<s.size() && (s[i]=='+' || s[i]=='-') &&
                ((prev>='a' && prev<='z') || prev==']' || prev=='S' || digit(prev));
            out+=charge ? Sup[c-'0'] : Sub[c-'0'];
        }
        else if (formula && (c=='+' || c=='-') &&
                 (i==s.size() || s[i]==' ' || s[i]=='(')) out+=c=='+'?"⁺":"⁻";
        else
        {
            if (c==' ' || c=='+') formula=false;
            if (c>='A' && c<='Z') formula=true;
            if (c=='<') out+="&lt;";
            else if (c=='>') out+="&gt;";
            else if (c=='&') out+="&amp;";
            else out+=c;
        }
    }
    return out;
}
}
