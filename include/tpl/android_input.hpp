#pragma once
#include <tpl/platform.hpp>
#include <tpl/gamepad.hpp>
#if defined(__ANDROID__)
#include <android/input.h>
#include <android/keycodes.h>
namespace tpl {
// Android supplies Linux scancodes for physical keyboards. Zero means no physical code.
[[nodiscard]] inline Status feed_android_input(Platform& p,Window w,const AInputEvent* input) noexcept {
 if(!input)return {Error::invalid_argument};auto type=AInputEvent_getType(input);
 if(type==AINPUT_EVENT_TYPE_KEY){auto action=AKeyEvent_getAction(input);if(action!=AKEY_EVENT_ACTION_DOWN&&action!=AKEY_EVENT_ACTION_UP)return {Error::unsupported};auto scan=AKeyEvent_getScanCode(input);return p.feed_mobile_event({action==AKEY_EVENT_ACTION_DOWN?EventType::key_down:EventType::key_up,w,0,0,0,static_cast<uint32_t>(key_from_evdev(scan)),AKeyEvent_getKeyCode(input)});}
 if(type!=AINPUT_EVENT_TYPE_MOTION)return {Error::unsupported};auto action=AMotionEvent_getAction(input);auto masked=action&AMOTION_EVENT_ACTION_MASK;auto count=AMotionEvent_getPointerCount(input);auto source=AInputEvent_getSource(input);
 if((source&AINPUT_SOURCE_MOUSE)==AINPUT_SOURCE_MOUSE){auto x=static_cast<int>(AMotionEvent_getX(input,0)),y=static_cast<int>(AMotionEvent_getY(input,0));if(masked==AMOTION_EVENT_ACTION_SCROLL)return p.feed_mobile_event({EventType::scroll,w,0,static_cast<int>(AMotionEvent_getAxisValue(input,AMOTION_EVENT_AXIS_HSCROLL,0)*120),static_cast<int>(AMotionEvent_getAxisValue(input,AMOTION_EVENT_AXIS_VSCROLL,0)*120)});if(masked==AMOTION_EVENT_ACTION_DOWN||masked==AMOTION_EVENT_ACTION_UP)return p.feed_mobile_event({masked==AMOTION_EVENT_ACTION_DOWN?EventType::mouse_down:EventType::mouse_up,w,0,x,y,0});return p.feed_mobile_event({EventType::mouse_move,w,0,x,y});}
 if((source&AINPUT_SOURCE_TOUCHSCREEN)!=AINPUT_SOURCE_TOUCHSCREEN&&(source&AINPUT_SOURCE_STYLUS)!=AINPUT_SOURCE_STYLUS)return {Error::unsupported};
 auto send=[&](size_t i,EventType t){auto tool=AMotionEvent_getToolType(input,i);if(tool==AMOTION_EVENT_TOOL_TYPE_STYLUS||tool==AMOTION_EVENT_TOOL_TYPE_ERASER){t=t==EventType::touch_down?EventType::pen_down:t==EventType::touch_up?EventType::pen_up:t==EventType::touch_cancel?EventType::pen_cancel:EventType::pen_move;}PointerAttributes a{};auto pressure=AMotionEvent_getPressure(input,i);if(pressure>=0){a.has_pressure=true;a.pressure=static_cast<uint16_t>(std::min(pressure,1.f)*65535.f);}return p.feed_mobile_event({t,w,0,static_cast<int>(AMotionEvent_getX(input,i)),static_cast<int>(AMotionEvent_getY(input,i)),static_cast<uint32_t>(AMotionEvent_getPointerId(input,i)),pack_pointer(a)});};
 if(masked==AMOTION_EVENT_ACTION_MOVE||masked==AMOTION_EVENT_ACTION_CANCEL){for(size_t i=0;i<count;++i){auto s=send(i,masked==AMOTION_EVENT_ACTION_MOVE?EventType::touch_move:EventType::touch_cancel);if(!s)return s;}return {};}
 auto i=static_cast<size_t>((action&AMOTION_EVENT_ACTION_POINTER_INDEX_MASK)>>AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);if(i>=count)return {Error::invalid_argument};if(masked==AMOTION_EVENT_ACTION_DOWN||masked==AMOTION_EVENT_ACTION_POINTER_DOWN)return send(i,EventType::touch_down);if(masked==AMOTION_EVENT_ACTION_UP||masked==AMOTION_EVENT_ACTION_POINTER_UP)return send(i,EventType::touch_up);return {Error::unsupported};
}
// Caller associates this state with AInputEvent_getDeviceId(), then exposes it via init_provider.
[[nodiscard]] inline bool feed_android_gamepad(GamepadState& s,const AInputEvent* input) noexcept {
 if(!input)return false;const auto source=AInputEvent_getSource(input);if((source&AINPUT_SOURCE_GAMEPAD)!=AINPUT_SOURCE_GAMEPAD&&(source&AINPUT_SOURCE_JOYSTICK)!=AINPUT_SOURCE_JOYSTICK)return false;
 auto type=AInputEvent_getType(input);if(type==AINPUT_EVENT_TYPE_KEY){PadButton b;switch(AKeyEvent_getKeyCode(input)){case AKEYCODE_BUTTON_A:b=PadButton::a;break;case AKEYCODE_BUTTON_B:b=PadButton::b;break;case AKEYCODE_BUTTON_X:b=PadButton::x;break;case AKEYCODE_BUTTON_Y:b=PadButton::y;break;case AKEYCODE_BUTTON_L1:b=PadButton::left_shoulder;break;case AKEYCODE_BUTTON_R1:b=PadButton::right_shoulder;break;case AKEYCODE_BUTTON_THUMBL:b=PadButton::left_stick;break;case AKEYCODE_BUTTON_THUMBR:b=PadButton::right_stick;break;case AKEYCODE_BUTTON_START:b=PadButton::start;break;case AKEYCODE_BUTTON_SELECT:b=PadButton::back;break;case AKEYCODE_DPAD_UP:b=PadButton::up;break;case AKEYCODE_DPAD_DOWN:b=PadButton::down;break;case AKEYCODE_DPAD_LEFT:b=PadButton::left;break;case AKEYCODE_DPAD_RIGHT:b=PadButton::right;break;default:return false;}auto mask=static_cast<uint16_t>(b);auto a=AKeyEvent_getAction(input);if(a==AKEY_EVENT_ACTION_DOWN)s.buttons|=mask;else if(a==AKEY_EVENT_ACTION_UP)s.buttons&=~mask;else return false;}
 else if(type==AINPUT_EVENT_TYPE_MOTION){auto v=[&](int axis){return AMotionEvent_getAxisValue(input,axis,0);};auto cv=[](float x){return static_cast<int16_t>(std::clamp(x,-1.f,1.f)*(x<0?32768.f:32767.f));};s.lx=cv(v(AMOTION_EVENT_AXIS_X));s.ly=cv(-v(AMOTION_EVENT_AXIS_Y));s.rx=cv(v(AMOTION_EVENT_AXIS_Z));s.ry=cv(-v(AMOTION_EVENT_AXIS_RZ));s.lt=static_cast<uint8_t>(std::clamp(std::max(v(AMOTION_EVENT_AXIS_LTRIGGER),v(AMOTION_EVENT_AXIS_BRAKE)),0.f,1.f)*255);s.rt=static_cast<uint8_t>(std::clamp(std::max(v(AMOTION_EVENT_AXIS_RTRIGGER),v(AMOTION_EVENT_AXIS_GAS)),0.f,1.f)*255);}
 else return false;s.connected=true;++s.packet;return true;
}
}
#endif
