#include "toast_window.h"
#include <gdiplus.h>
#include <objidl.h>
#pragma comment( lib, "Gdiplus.lib" )
using namespace Gdiplus;
const wchar_t* TOAST_WINDOW_CLASS = L"ToastNotificationWindow";
static bool s_window_class_registered = false;
std::map<HWND, ToastWindow*>& ToastWindow::get_window_map()
{
  static std::map<HWND, ToastWindow*> s_window_map;
  return s_window_map;
}
static LRESULT CALLBACK ToastWindow_WndProc( HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam )
{
  return ToastWindow::window_proc( hwnd, msg, wparam, lparam );
}
bool ToastWindow::register_window_class()
{
  if ( s_window_class_registered )
    return true;
  WNDCLASSEX wcex = { 0 };
  wcex.cbSize = sizeof( WNDCLASSEX );
  wcex.style = CS_HREDRAW | CS_VREDRAW;
  wcex.lpfnWndProc = ToastWindow_WndProc;
  wcex.hInstance = GetModuleHandle( NULL );
  wcex.hCursor = LoadCursor( NULL, IDC_ARROW );
  wcex.hbrBackground = NULL;
  wcex.lpszClassName = TOAST_WINDOW_CLASS;
  if ( !RegisterClassEx( &wcex ) )
  {
    OutputDebugStringA( "[toast-daemon] register_window_class: RegisterClassEx 실패\n" );
    return false;
  }
  OutputDebugStringA( "[toast-daemon] register_window_class: 성공\n" );
  s_window_class_registered = true;
  return true;
}
ToastWindow::ToastWindow( const ToastMessage& msg ) : m_hwnd( NULL ), m_message( msg ), m_is_visible( false ), m_is_clicked( false ), m_width( ToastConst::DEFAULT_WIDTH ), m_height( ToastConst::DEFAULT_HEIGHT ), m_timer_id( 0 )
{
  if ( !m_message.subject.empty() && !m_message.message.empty() )
  {
    m_height = ToastConst::DEFAULT_HEIGHT + 20;
  }
  create_window();
}
ToastWindow::~ToastWindow()
{
  if ( m_timer_id != 0 && m_hwnd != NULL )
  {
    KillTimer( m_hwnd, m_timer_id );
    m_timer_id = 0;
  }
  if ( m_hwnd != NULL )
  {
    get_window_map().erase( m_hwnd );
    DestroyWindow( m_hwnd );
    m_hwnd = NULL;
  }
}
void ToastWindow::create_window()
{
  if ( !register_window_class() )
  {
    OutputDebugStringA( "[toast-daemon] create_window: register_window_class() 실패\n" );
    return;
  }
  DWORD ex_style = WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
  m_hwnd = CreateWindowEx( ex_style, TOAST_WINDOW_CLASS, L"Toast Notification", WS_POPUP, 0, 0, m_width, m_height, NULL, NULL, GetModuleHandle( NULL ), NULL );
  if ( !m_hwnd )
  {
    OutputDebugStringA( "[toast-daemon] create_window: CreateWindowEx 실패\n" );
    return;
  }
  get_window_map()[m_hwnd] = this;
  OutputDebugStringA( ( std::string( "[toast-daemon] create_window: HWND 등록 " ) + std::to_string( ( uintptr_t )m_hwnd ) + "\n" ).c_str() );
  BOOL posres = SetWindowPos( m_hwnd, HWND_TOPMOST, 0, 0, m_width, m_height, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW | SWP_NOACTIVATE );
  OutputDebugStringA( ( std::string( "[toast-daemon] create_window: SetWindowPos 결과 " ) + std::to_string( posres ) + "\n" ).c_str() );
}
void ToastWindow::show()
{
  if ( !m_hwnd )
    return;
  ShowWindow( m_hwnd, SW_SHOWNOACTIVATE );
  UpdateWindow( m_hwnd );
  m_is_visible = true;
  OutputDebugStringA( "[toast-daemon] ToastWindow::show() called\n" );
  OutputDebugStringA( ( std::string( "[toast-daemon] duration=" ) + std::to_string( m_message.duration ) + "\n" ).c_str() );
  SendMessage( m_hwnd, WM_USER + 1, 0, 0 );
  if ( !m_message.is_persistent && m_message.duration > 0 )
  {
    m_timer_id = SetTimer( m_hwnd, 1, m_message.duration * 1000, NULL );
    OutputDebugStringA( "[toast-daemon] SetTimer called\n" );
  }
}
void ToastWindow::hide()
{
  OutputDebugStringA( "[toast-daemon] ToastWindow::hide() called\n" );
  if ( !m_hwnd )
    return;
  if ( m_timer_id != 0 )
  {
    KillTimer( m_hwnd, m_timer_id );
    m_timer_id = 0;
  }
  ShowWindow( m_hwnd, SW_HIDE );
  m_is_visible = false;
}
void ToastWindow::update_position( int x, int y )
{
  if ( !m_hwnd )
    return;
  SetWindowPos( m_hwnd, NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE );
}
void ToastWindow::render()
{
  if ( !m_hwnd )
  {
    OutputDebugStringA( "[toast-daemon] render() m_hwnd is NULL\n" );
    return;
  }
  try
  {
    OutputDebugStringA( "[toast-daemon] render() try 진입\n" );
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint( m_hwnd, &ps );
    OutputDebugStringA( ( std::string( "[toast-daemon] render() BeginPaint hdc=" ) + std::to_string( ( uintptr_t )hdc ) + ", hwnd=" + std::to_string( ( uintptr_t )m_hwnd ) + "\n" ).c_str() );
    RECT rc;
    GetClientRect( m_hwnd, &rc );
    int width = rc.right - rc.left;
    int height = rc.bottom - rc.top;
    Gdiplus::Color bg_color = ColorUtil::colorref_to_gdiplus_color( m_message.bg_color );
    OutputDebugStringA( ( std::string( "[toast-daemon] render() bg_color ARGB=" ) + std::to_string( bg_color.GetValue() ) + "\n" ).c_str() );
    Gdiplus::SolidBrush bg_brush( bg_color );
    OutputDebugStringA( "[toast-daemon] render() Graphics 생성 시도\n" );
    Gdiplus::Graphics graphics( hdc );
    OutputDebugStringA( "[toast-daemon] render() Graphics 생성 성공\n" );
    graphics.FillRectangle( &bg_brush, 0, 0, width, height );
    Gdiplus::Color text_color = ColorUtil::colorref_to_gdiplus_color( m_message.text_color );
    OutputDebugStringA( ( std::string( "[toast-daemon] render() text_color ARGB=" ) + std::to_string( text_color.GetValue() ) + "\n" ).c_str() );
    Gdiplus::SolidBrush text_brush( text_color );
    std::wstring wsubject = StringUtil::to_wstring( m_message.subject );
    std::wstring wmessage = StringUtil::to_wstring( m_message.message );
    Gdiplus::FontFamily* fontFamily = new Gdiplus::FontFamily( ToastConst::FONT_FAMILY );
    if ( fontFamily->GetLastStatus() != Gdiplus::Ok )
    {
      delete fontFamily;
      fontFamily = new Gdiplus::FontFamily( ToastConst::FONT_FAMILY_FALLBACK );
    }
    Gdiplus::Font subjectFont( fontFamily, ( Gdiplus::REAL )ToastConst::SUBJECT_FONT_SIZE, ToastConst::SUBJECT_FONT_BOLD ? Gdiplus::FontStyleBold : Gdiplus::FontStyleRegular, Gdiplus::UnitPoint );
    Gdiplus::Font messageFont( fontFamily, ( Gdiplus::REAL )ToastConst::MESSAGE_FONT_SIZE, Gdiplus::FontStyleRegular, Gdiplus::UnitPoint );
    Gdiplus::RectF layoutRect( 10, 10, ( Gdiplus::REAL )width - 20, ( Gdiplus::REAL )height - 20 );
    Gdiplus::RectF subjectRect = layoutRect;
    Gdiplus::RectF messageRect = layoutRect;
    float subjectHeight = 0;
    if ( !m_message.subject.empty() )
    {
      graphics.MeasureString( wsubject.c_str(), -1, &subjectFont, layoutRect, &subjectRect );
      subjectHeight = subjectRect.Height;
      graphics.DrawString( wsubject.c_str(), -1, &subjectFont, layoutRect, NULL, &text_brush );
    }
    if ( !m_message.message.empty() )
    {
      messageRect.Y += subjectHeight;
      messageRect.Height -= subjectHeight;
      graphics.DrawString( wmessage.c_str(), -1, &messageFont, messageRect, NULL, &text_brush );
    }
    delete fontFamily;
    OutputDebugStringA( "[toast-daemon] render() DrawString 호출 완료\n" );
    EndPaint( m_hwnd, &ps );
    OutputDebugStringA( "[toast-daemon] render() 끝\n" );
  }
  catch ( const std::exception& e )
  {
    OutputDebugStringA( ( std::string( "[toast-daemon] render() 예외: " ) + e.what() + "\n" ).c_str() );
  }
  OutputDebugStringA( "[toast-daemon] ToastWindow::render() 함수 전체 종료\n" );
}
bool ToastWindow::is_expired() const
{
  if ( m_message.is_persistent || m_message.duration <= 0 )
  {
    return false;
  }
  SYSTEMTIME now;
  GetSystemTime( &now );
  FILETIME ft_create, ft_now;
  SystemTimeToFileTime( &m_message.create_time, &ft_create );
  SystemTimeToFileTime( &now, &ft_now );
  ULARGE_INTEGER ul_create, ul_now;
  ul_create.LowPart = ft_create.dwLowDateTime;
  ul_create.HighPart = ft_create.dwHighDateTime;
  ul_now.LowPart = ft_now.dwLowDateTime;
  ul_now.HighPart = ft_now.dwHighDateTime;
  ULONGLONG diff_seconds = ( ul_now.QuadPart - ul_create.QuadPart ) / 10000000ULL;
  return diff_seconds >= static_cast<ULONGLONG>( m_message.duration );
}
void ToastWindow::reset_duration( int new_duration )
{
  if ( m_timer_id != 0 && m_hwnd != NULL )
  {
    KillTimer( m_hwnd, m_timer_id );
    m_timer_id = 0;
  }
  m_message.duration = new_duration;
  m_message.is_persistent = ( new_duration == -1 );
  GetSystemTime( &m_message.create_time );
  if ( !m_message.is_persistent && m_message.duration > 0 && m_hwnd != NULL )
  {
    m_timer_id = SetTimer( m_hwnd, 1, m_message.duration * 1000, NULL );
  }
}
void ToastWindow::on_click()
{
  m_is_clicked = true;
  hide();
}
void ToastWindow::on_timer()
{
  OutputDebugStringA( "[toast-daemon] ToastWindow::on_timer() called\n" );
  hide();
}
LRESULT CALLBACK ToastWindow::window_proc( HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam )
{
  OutputDebugStringA( ( std::string( "[toast-daemon] window_proc: hwnd=" ) + std::to_string( ( uintptr_t )hwnd ) + ", msg=" + std::to_string( msg ) + "\n" ).c_str() );
  switch ( msg )
  {
    case WM_PAINT:
      OutputDebugStringA( "[toast-daemon] window_proc: WM_PAINT\n" );
      PostMessage( hwnd, WM_USER + 1, 0, 0 );
      return 0;
    case WM_USER + 1:
    {
      OutputDebugStringA( "[toast-daemon] window_proc: WM_USER+1 진입\n" );
      ToastWindow* self = get_window_map().count( hwnd ) ? get_window_map()[hwnd] : nullptr;
      if ( self )
      {
        OutputDebugStringA( "[toast-daemon] window_proc: render() 호출\n" );
        self->render();
      }
      else
      {
        OutputDebugStringA( "[toast-daemon] window_proc: self == nullptr\n" );
      }
      return 0;
    }
    case WM_CLOSE:
      OutputDebugStringA( "[toast-daemon] window_proc: WM_CLOSE\n" );
      DestroyWindow( hwnd );
      return 0;
    case WM_DESTROY:
      OutputDebugStringA( "[toast-daemon] window_proc: WM_DESTROY\n" );
      ToastWindow::get_window_map().erase( hwnd );
      return 0;
    case WM_LBUTTONUP:
    {
      auto& window_map = get_window_map();
      auto it = window_map.find( hwnd );
      if ( it != window_map.end() )
      {
        ToastWindow* window = it->second;
        window->on_click();
      }
      return 0;
    }
    case WM_TIMER:
    {
      auto& window_map = get_window_map();
      auto it = window_map.find( hwnd );
      if ( it != window_map.end() )
      {
        ToastWindow* window = it->second;
        if ( wparam == window->m_timer_id )
        {
          window->on_timer();
        }
      }
      return 0;
    }
  }
  return DefWindowProc( hwnd, msg, wparam, lparam );
}
