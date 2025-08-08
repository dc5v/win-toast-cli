#pragma once
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
// clang-format off
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
// clang-format on
using namespace Gdiplus;
#pragma comment( lib, "gdiplus.lib" )
#include <algorithm>
#include <atomic>
#include <iomanip>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>
#include "nlohmann/json.hpp"
using json = nlohmann::json;
int mm_to_px( double mm, int dpi = 0 );
namespace ToastConst
{
  extern const char* SERVER_ADDR;
  extern const unsigned short SERVER_PORT;
  extern const char* MUTEX_NAME;
  extern const int DEFAULT_WIDTH;
  extern const int DEFAULT_HEIGHT;
  extern const int DEFAULT_DURATION;
  extern const int DEFAULT_POSITION;
  extern const COLORREF DEFAULT_BG_COLOR;
  extern const COLORREF DEFAULT_BORDER_COLOR;
  extern const COLORREF DEFAULT_TEXT_COLOR;
  extern const int IDLE_TIMEOUT_SECONDS;
  extern const int CORNER_RADIUS;
  extern const int TOAST_SPACING;
  extern const int WINDOW_MARGIN;
  extern const int SUBJECT_FONT_SIZE;
  extern const int MESSAGE_FONT_SIZE;
  extern const wchar_t* FONT_FAMILY;
  extern const wchar_t* FONT_FAMILY_FALLBACK;
  extern const bool SUBJECT_FONT_BOLD;
} // namespace ToastConst
struct ToastMessage
{
  int id;
  std::string subject;
  std::string message;
  std::string text;
  COLORREF bg_color;
  COLORREF border_color;
  COLORREF text_color;
  COLORREF subject_color;
  int duration;
  int position;
  bool is_persistent;
  SYSTEMTIME create_time;
  ToastMessage() : id( 0 ), subject( "" ), message( "" ), text( "" ), bg_color( ToastConst::DEFAULT_BG_COLOR ), border_color( ToastConst::DEFAULT_BORDER_COLOR ), text_color( ToastConst::DEFAULT_TEXT_COLOR ), subject_color( ToastConst::DEFAULT_TEXT_COLOR ), duration( ToastConst::DEFAULT_DURATION ), position( ToastConst::DEFAULT_POSITION ), is_persistent( false )
  {
    GetSystemTime( &create_time );
  }
};
class GdiPlusInit
{
public:
  GdiPlusInit() : m_token( 0 ), m_initialized( false )
  {
    GdiplusStartupInput input;
    Status status = GdiplusStartup( &m_token, &input, nullptr );
    m_initialized = ( status == Ok );
    if ( !m_initialized )
    {
      throw std::runtime_error( "Failed to initialize GDI+" );
    }
  }
  ~GdiPlusInit()
  {
    if ( m_initialized )
    {
      GdiplusShutdown( m_token );
    }
  }
  bool is_initialized() const
  {
    return m_initialized;
  }

private:
  ULONG_PTR m_token;
  bool m_initialized;
  GdiPlusInit( const GdiPlusInit& ) = delete;
  GdiPlusInit& operator=( const GdiPlusInit& ) = delete;
};
class DcGuard
{
public:
  DcGuard( HDC dc, HWND hwnd = NULL ) : m_dc( dc ), m_hwnd( hwnd )
  {
  }
  ~DcGuard()
  {
    if ( m_dc )
    {
      if ( m_hwnd )
      {
        ReleaseDC( m_hwnd, m_dc );
      }
      else
      {
        DeleteDC( m_dc );
      }
    }
  }
  HDC get() const
  {
    return m_dc;
  }
  operator HDC() const
  {
    return m_dc;
  }
  DcGuard( const DcGuard& ) = delete;
  DcGuard& operator=( const DcGuard& ) = delete;
  DcGuard( DcGuard&& ) = delete;
  DcGuard& operator=( DcGuard&& ) = delete;

private:
  HDC m_dc;
  HWND m_hwnd;
};
template <typename T>
class GdiObjGuard
{
public:
  GdiObjGuard( T object ) : m_object( object )
  {
  }
  ~GdiObjGuard()
  {
    if ( m_object )
    {
      DeleteObject( m_object );
    }
  }
  T get() const
  {
    return m_object;
  }
  operator T() const
  {
    return m_object;
  }
  GdiObjGuard( const GdiObjGuard& ) = delete;
  GdiObjGuard& operator=( const GdiObjGuard& ) = delete;
  GdiObjGuard( GdiObjGuard&& ) = delete;
  GdiObjGuard& operator=( GdiObjGuard&& ) = delete;

private:
  T m_object;
};
class HandleGuard
{
public:
  HandleGuard( HANDLE handle ) : m_handle( handle )
  {
  }
  ~HandleGuard()
  {
    if ( m_handle && m_handle != INVALID_HANDLE_VALUE )
    {
      CloseHandle( m_handle );
    }
  }
  HANDLE get() const
  {
    return m_handle;
  }
  operator HANDLE() const
  {
    return m_handle;
  }
  bool is_valid() const
  {
    return m_handle && m_handle != INVALID_HANDLE_VALUE;
  }
  HandleGuard( const HandleGuard& ) = delete;
  HandleGuard& operator=( const HandleGuard& ) = delete;
  HandleGuard( HandleGuard&& ) = delete;
  HandleGuard& operator=( HandleGuard&& ) = delete;

private:
  HANDLE m_handle;
};
namespace ColorUtil
{
  COLORREF hex_to_colorref_with_alpha( const std::string& hex );
  COLORREF hex_to_colorref( const std::string& hex );
  Gdiplus::Color colorref_to_gdiplus_color( COLORREF color );
} // namespace ColorUtil
namespace StringUtil
{
  std::wstring to_wstring( const std::string& str );
  std::vector<std::string> split( const std::string& str, char delimiter );
} // namespace StringUtil
std::string get_last_error_message();
