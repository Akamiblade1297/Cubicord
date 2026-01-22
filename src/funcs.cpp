#include "funcs.h"

std::string split(std::string& str, std::string del, Substr ret) {
    if ( del.size() == 0 || str.size() == 0 ) return "";
    std::string strc = str;
    for ( int i = 0 ; i <= str.size()-del.size() ; i++ ) {
        if ( strc.substr(i, del.size()) == del ) {
            std::string left = strc.substr(0, i);
            std::string right = strc.substr(i+del.size());
            switch ( ret ) {
                case LEFT:
                    str = right;
                    return left;
                case RIGHT:
                    str = left;
                    return right;
            }
        }
    } return "";
}
