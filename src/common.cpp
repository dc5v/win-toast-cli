#include "common.h"
#include <gdiplus.h>
using namespace Gdiplus;
int mm_to_px( double mm, int dpi )
{
  if ( dpi == 0 )
  {
    HDC screen = GetDC( NULL );
    dpi = GetDeviceCaps( screen, LOGPIXELSX );
    ReleaseDC( NULL, screen );
  }
  return static_cast<int>( mm * dpi / 25.4 + 0.5 );
}
namespace ToastConst
{
  const char* SERVER_ADDR = "127.0.0.1";
  const unsigned short SERVER_PORT = 12345;
  const char* MUTEX_NAME = "Global\\ToastNotificationMutex";
  const int DEFAULT_WIDTH = mm_to_px( 60.0 );
  const int DEFAULT_HEIGHT = mm_to_px( 60.0 );
  const int DEFAULT_DURATION = 5;
  const int DEFAULT_POSITION = 4;
  const COLORREF DEFAULT_BG_COLOR = 0xFFFFFFFF;
  const COLORREF DEFAULT_BORDER_COLOR = 0x000000FF;
  const COLORREF DEFAULT_TEXT_COLOR = 0X000000FF;
  const int IDLE_TIMEOUT_SECONDS = 60;
  const int CORNER_RADIUS = 10;
  const int TOAST_SPACING = 10;
  const int WINDOW_MARGIN = 10;
  const int SUBJECT_FONT_SIZE = 14;
  const int MESSAGE_FONT_SIZE = 10;
  const wchar_t* FONT_FAMILY = L"Malgun Gothic";
  const wchar_t* FONT_FAMILY_FALLBACK = L"Arial";
  const bool SUBJECT_FONT_BOLD = true;
} // namespace ToastConst
namespace ColorUtil
{
  COLORREF hex_to_colorref_with_alpha( const std::string& hex )
  {
    if ( hex.empty() )
      return ToastConst::DEFAULT_BG_COLOR;
    std::string color_hex = hex;
    if ( color_hex[0] == '#' )
      color_hex = color_hex.substr( 1 );
    if ( color_hex.length() != 8 )
      return ToastConst::DEFAULT_BG_COLOR;
    for ( char c : color_hex )
    {
      if ( !isxdigit( c ) )
        return ToastConst::DEFAULT_BG_COLOR;
    }
    unsigned int value = std::stoul( color_hex, nullptr, 16 );
    BYTE r = ( value >> 24 ) & 0xFF;
    BYTE g = ( value >> 16 ) & 0xFF;
    BYTE b = ( value >> 8 ) & 0xFF;
    BYTE a = value & 0xFF;
    return RGB( r, g, b ) | ( a << 24 );
  }
  COLORREF hex_to_colorref( const std::string& hex )
  {
    if ( hex.empty() )
      return ToastConst::DEFAULT_TEXT_COLOR;
    std::string color_hex = hex;
    if ( color_hex[0] == '#' )
      color_hex = color_hex.substr( 1 );
    if ( color_hex.length() != 6 )
      return ToastConst::DEFAULT_TEXT_COLOR;
    for ( char c : color_hex )
      if ( !isxdigit( c ) )
        return ToastConst::DEFAULT_TEXT_COLOR;
    unsigned int value = std::stoul( color_hex, nullptr, 16 );
    BYTE r = ( value >> 16 ) & 0xFF;
    BYTE g = ( value >> 8 ) & 0xFF;
    BYTE b = value & 0xFF;
    return RGB( r, g, b );
  }
  Color colorref_to_gdiplus_color_ex( COLORREF color )
  {
    BYTE alpha = ( color >> 24 ) & 0xFF;
    BYTE red = GetRValue( color );
    BYTE green = GetGValue( color );
    BYTE blue = GetBValue( color );
    return Color( ( ( DWORD )alpha << 24 ) | ( ( DWORD )red << 16 ) | ( ( DWORD )green << 8 ) | ( DWORD )blue );
  }
  Gdiplus::Color colorref_to_gdiplus_color( COLORREF color )
  {
    BYTE red = GetRValue( color );
    BYTE green = GetGValue( color );
    BYTE blue = GetBValue( color );
    return Gdiplus::Color( 255, red, green, blue );
  }
} // namespace ColorUtil
namespace StringUtil
{
  std::wstring to_wstring( const std::string& str )
  {
    if ( str.empty() )
      return std::wstring();
    int size_needed = MultiByteToWideChar( CP_UTF8, 0, str.c_str(), -1, nullptr, 0 );
    if ( size_needed <= 0 )
      throw std::runtime_error( "Failed to convert string to wide string" );
    std::wstring result( size_needed, 0 );
    MultiByteToWideChar( CP_UTF8, 0, str.c_str(), -1, &result[0], size_needed );
    result.pop_back();
    return result;
  }
  std::vector<std::string> split( const std::string& str, char delimiter )
  {
    std::vector<std::string> tokens;
    std::stringstream ss( str );
    std::string token;
    while ( std::getline( ss, token, delimiter ) )
      tokens.push_back( token );
    return tokens;
  }
} // namespace StringUtil
std::string get_last_error_message()
{
  DWORD error_code = GetLastError();
  if ( error_code == 0 )
    return "No error";
  LPSTR buffer = nullptr;
  size_t size = FormatMessageA( FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr, error_code, MAKELANGID( LANG_NEUTRAL, SUBLANG_DEFAULT ), reinterpret_cast<LPSTR>( &buffer ), 0, nullptr );
  std::string message;
  if ( buffer )
  {
    message = std::string( buffer, size );
    LocalFree( buffer );
    message.erase( std::remove( message.begin(), message.end(), '\n' ), message.end() );
    message.erase( std::remove( message.begin(), message.end(), '\r' ), message.end() );
  }
  else
  {
    message = "Error code: " + std::to_string( error_code );
  }
  return message;
}