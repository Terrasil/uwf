#pragma once
#include <cstdint>
#include <array>
namespace tpl {
// USB HID keyboard page (0x07). Physical positions, not text or layout symbols.
enum class Key : std::uint16_t {
 unknown=0,a=4,b,c,d,e,f,g,h,i,j,k,l,m,n,o,p,q,r,s,t,u,v,w,x,y,z,
 digit1=30,digit2,digit3,digit4,digit5,digit6,digit7,digit8,digit9,digit0,
 enter=40,escape,backspace,tab,space,minus,equal,left_bracket,right_bracket,backslash,
 non_us_hash,semicolon,apostrophe,grave,comma,period,slash,caps_lock,
 f1=58,f2,f3,f4,f5,f6,f7,f8,f9,f10,f11,f12,print_screen,scroll_lock,pause,insert,home,page_up,del,end,page_down,right,left,down,up,num_lock,
 keypad_divide,keypad_multiply,keypad_minus,keypad_plus,keypad_enter,keypad1,keypad2,keypad3,keypad4,keypad5,keypad6,keypad7,keypad8,keypad9,keypad0,keypad_decimal,non_us_backslash,application,power,keypad_equal,f13,f14,f15,f16,f17,f18,f19,f20,f21,f22,f23,f24,
 left_control=224,left_shift,left_alt,left_gui,right_control,right_shift,right_alt,right_gui
};
namespace detail {
// Linux evdev and PC set-1 share these common key positions. Extended keys differ.
inline constexpr auto pc_keys=[] consteval {std::array<Key,128> table{};using enum Key;
 table[1]=escape;for(unsigned i=0;i<10;++i)table[2+i]=static_cast<Key>(30+i);
 table[12]=minus;table[13]=equal;table[14]=backspace;table[15]=tab;
 constexpr Key row1[]={q,w,e,r,t,y,u,i,o,p};for(unsigned i=0;i<10;++i)table[16+i]=row1[i];
 table[26]=left_bracket;table[27]=right_bracket;table[28]=enter;table[29]=left_control;
 constexpr Key row2[]={a,s,d,f,g,h,j,k,l};for(unsigned i=0;i<9;++i)table[30+i]=row2[i];
 table[39]=semicolon;table[40]=apostrophe;table[41]=grave;table[42]=left_shift;table[43]=backslash;
 constexpr Key row3[]={z,x,c,v,b,n,m};for(unsigned i=0;i<7;++i)table[44+i]=row3[i];
 table[51]=comma;table[52]=period;table[53]=slash;table[54]=right_shift;table[55]=keypad_multiply;table[56]=left_alt;table[57]=space;table[58]=caps_lock;
 for(unsigned i=0;i<10;++i)table[59+i]=static_cast<Key>(58+i);table[69]=num_lock;table[70]=scroll_lock;
 table[71]=keypad7;table[72]=keypad8;table[73]=keypad9;table[74]=keypad_minus;table[75]=keypad4;table[76]=keypad5;table[77]=keypad6;table[78]=keypad_plus;table[79]=keypad1;table[80]=keypad2;table[81]=keypad3;table[82]=keypad0;table[83]=keypad_decimal;table[86]=non_us_backslash;table[87]=f11;table[88]=f12;return table;}();
}
[[nodiscard]] constexpr Key key_from_evdev(unsigned code) noexcept {using enum Key;if(code>=183&&code<=194)return static_cast<Key>(static_cast<unsigned>(f13)+code-183);switch(code){case 116:return power;case 117:return keypad_equal;case 96:return keypad_enter;case 97:return right_control;case 98:return keypad_divide;case 99:return print_screen;case 100:return right_alt;case 102:return home;case 103:return up;case 104:return page_up;case 105:return left;case 106:return right;case 107:return end;case 108:return down;case 109:return page_down;case 110:return insert;case 111:return del;case 119:return pause;case 125:return left_gui;case 126:return right_gui;case 127:return application;default:return code<detail::pc_keys.size()?detail::pc_keys[code]:unknown;}}
[[nodiscard]] constexpr Key key_from_win32(unsigned code) noexcept {using enum Key;if(code>=0x64&&code<=0x6e)return static_cast<Key>(static_cast<unsigned>(f13)+code-0x64);if(code==0x76)return f24;if(code<128)return detail::pc_keys[code];switch(code){case 0x11c:return keypad_enter;case 0x11d:return right_control;case 0x135:return keypad_divide;case 0x137:return print_screen;case 0x138:return right_alt;case 0x147:return home;case 0x148:return up;case 0x149:return page_up;case 0x14b:return left;case 0x14d:return right;case 0x14f:return end;case 0x150:return down;case 0x151:return page_down;case 0x152:return insert;case 0x153:return del;case 0x15b:return left_gui;case 0x15c:return right_gui;case 0x15d:return application;default:return unknown;}}
[[nodiscard]] constexpr Key key_from_xcb(unsigned code) noexcept {return code>=8?key_from_evdev(code-8):Key::unknown;}
[[nodiscard]] constexpr Key key_from_cocoa(unsigned code) noexcept {using enum Key;constexpr Key map[]={a,s,d,f,h,g,z,x,c,v,non_us_backslash,b,q,w,e,r,y,t,digit1,digit2,digit3,digit4,digit6,digit5,equal,digit9,digit7,minus,digit8,digit0,right_bracket,o,u,left_bracket,i,p,enter,l,j,apostrophe,k,semicolon,backslash,comma,slash,n,m,period,tab,space,grave,backspace,unknown,escape,right_gui,left_gui,left_shift,caps_lock,left_alt,left_control,right_shift,right_alt,right_control};if(code<sizeof(map)/sizeof(*map))return map[code];switch(code){case 105:return f13;case 107:return f14;case 113:return f15;case 106:return f16;case 64:return f17;case 79:return f18;case 80:return f19;case 90:return f20;case 65:return keypad_decimal;case 67:return keypad_multiply;case 69:return keypad_plus;case 75:return keypad_divide;case 78:return keypad_minus;case 81:return keypad_equal;case 82:return keypad0;case 83:return keypad1;case 84:return keypad2;case 85:return keypad3;case 86:return keypad4;case 87:return keypad5;case 88:return keypad6;case 89:return keypad7;case 91:return keypad8;case 92:return keypad9;case 122:return f1;case 120:return f2;case 99:return f3;case 118:return f4;case 96:return f5;case 97:return f6;case 98:return f7;case 100:return f8;case 101:return f9;case 109:return f10;case 103:return f11;case 111:return f12;case 123:return left;case 124:return right;case 125:return down;case 126:return up;case 115:return home;case 119:return end;case 116:return page_up;case 121:return page_down;case 117:return del;case 76:return keypad_enter;default:return unknown;}}
}
