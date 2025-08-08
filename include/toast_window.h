#pragma once
#include "common.h"
using namespace Gdiplus;
class ToastWindow
{
public:
  ToastWindow( const ToastMessage& msg );
  ~ToastWindow();
  static LRESULT CALLBACK window_proc( HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam );
  void show();
  void hide();
  void update_position( int x, int y );
  bool is_visible() const
  {
    return m_is_visible;
  }
  bool is_expired() const;
  int get_id() const
  {
    return m_message.id;
  }
  int get_width() const
  {
    return m_width;
  }
  int get_height() const
  {
    return m_height;
  }
  int get_position() const
  {
    return m_message.position;
  }
  void reset_duration( int new_duration );

private:
  HWND m_hwnd;
  ToastMessage m_message;
  bool m_is_visible;
  bool m_is_clicked;
  int m_width;
  int m_height;
  UINT_PTR m_timer_id;
  void create_window();
  void render();
  void on_click();
  void on_timer();
  static bool register_window_class();
  static std::map<HWND, ToastWindow*>& get_window_map();
};
