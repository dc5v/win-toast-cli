#include <iostream>
#include <winsock2.h>
#include <ws2tcpip.h>
#include "common.h"
#pragma comment( lib, "ws2_32.lib" )
void print_help()
{
  std::cout << "Usage: toast-cli [command] [options]" << std::endl;
  std::cout << std::endl;
  std::cout << "Commands:" << std::endl;
  std::cout << "  --new [options]      Create a new toast notification" << std::endl;
  std::cout << "  --toast [options]    Control a specific toast notification" << std::endl;
  std::cout << "  --toast-all [options] Control all toast notifications" << std::endl;
  std::cout << "  --help               Show this help message" << std::endl;
  std::cout << std::endl;
  std::cout << "--new options:" << std::endl;
  std::cout << "  -id <id>             Toast ID (default: 0)" << std::endl;
  std::cout << "  -subject <subject>   Toast subject/title (optional)" << std::endl;
  std::cout << "  -message <message>   Toast message content (optional)" << std::endl;
  std::cout << "  -text <text>         Toast text (legacy, use -subject/-message instead)" << std::endl;
  std::cout << "  -background <color>  Background color in RGBA hex (default: FFFFFFFF)" << std::endl;
  std::cout << "  -border <color>      Border color in RGB hex (default: 000000)" << std::endl;
  std::cout << "  -color <color>       Text color in RGB hex (default: 000000)" << std::endl;
  std::cout << "  -stay <seconds>      Duration in seconds, -1 for persistent (default: 5)" << std::endl;
  std::cout << "  -position <1-4>      Position (1:top-left, 2:top-right, 3:bottom-left, 4:bottom-right, default: 4)" << std::endl;
  std::cout << std::endl;
  std::cout << "--toast options:" << std::endl;
  std::cout << "  -id <id>             Toast ID (required)" << std::endl;
  std::cout << "  -close               Close the toast" << std::endl;
  std::cout << "  -stay <seconds>      Reset duration in seconds, -1 for persistent" << std::endl;
  std::cout << std::endl;
  std::cout << "--toast-all options:" << std::endl;
  std::cout << "  -close               Close all toasts" << std::endl;
  std::cout << "  -stay <seconds>      Reset duration for all toasts, -1 for persistent" << std::endl;
}
bool process_new_command( const std::vector<std::string>& args, json& request )
{
  int id = 0;
  std::string subject;
  std::string message;
  std::string text;
  std::string bg_color = "FFFFFFFF";
  std::string border_color = "000000";
  std::string text_color = "000000";
  int duration = 5;
  int position = 4;
  for ( size_t i = 2; i < args.size(); i++ )
  {
    if ( args[i] == "-id" && i + 1 < args.size() )
    {
      try
      {
        id = std::stoi( args[++i] );
      }
      catch ( ... )
      {
        std::cerr << "Error: Invalid ID value: " << args[i] << std::endl;
        return false;
      }
    }
    else if ( args[i] == "-background" && i + 1 < args.size() )
    {
      bg_color = args[++i];
    }
    else if ( args[i] == "-border" && i + 1 < args.size() )
    {
      border_color = args[++i];
    }
    else if ( args[i] == "-color" && i + 1 < args.size() )
    {
      text_color = args[++i];
    }
    else if ( args[i] == "-stay" && i + 1 < args.size() )
    {
      try
      {
        duration = std::stoi( args[++i] );
      }
      catch ( ... )
      {
        std::cerr << "Error: Invalid duration value: " << args[i] << std::endl;
        return false;
      }
    }
    else if ( args[i] == "-position" && i + 1 < args.size() )
    {
      try
      {
        position = std::stoi( args[++i] );
        if ( position < 1 || position > 4 )
        {
          std::cerr << "Error: Position must be between 1 and 4" << std::endl;
          return false;
        }
      }
      catch ( ... )
      {
        std::cerr << "Error: Invalid position value: " << args[i] << std::endl;
        return false;
      }
    }
    else if ( args[i] == "-subject" && i + 1 < args.size() )
    {
      subject = args[++i];
    }
    else if ( args[i] == "-message" && i + 1 < args.size() )
    {
      message = args[++i];
    }
    else if ( args[i] == "-text" && i + 1 < args.size() )
    {
      text = args[++i];
    }
    else if ( args[i][0] != '-' && text.empty() && message.empty() )
    {
      text = args[i];
    }
  }
  if ( text.empty() && message.empty() && subject.empty() )
  {
    std::cerr << "Error: No content specified for toast. Use -subject, -message, or -text option" << std::endl;
    print_help();
    return false;
  }
  if ( !text.empty() && message.empty() )
  {
    message = text;
  }
  request["jsonrpc"] = "2.0";
  request["method"] = "newToast";
  request["id"] = 1;
  request["params"] = { { "id", std::to_string( id ) }, { "subject", subject }, { "message", message }, { "text", text }, { "bg_color", bg_color }, { "border_color", border_color }, { "text_color", text_color }, { "duration", std::to_string( duration ) }, { "position", std::to_string( position ) } };
  return true;
}
bool process_toast_command( const std::vector<std::string>& args, json& request )
{
  int id = -1;
  bool is_close = false;
  int stay_duration = -999;
  for ( size_t i = 2; i < args.size(); i++ )
  {
    if ( args[i] == "-id" && i + 1 < args.size() )
    {
      try
      {
        id = std::stoi( args[++i] );
      }
      catch ( ... )
      {
        std::cerr << "Error: Invalid ID value: " << args[i] << std::endl;
        return false;
      }
    }
    else if ( args[i] == "-close" )
    {
      is_close = true;
    }
    else if ( args[i] == "-stay" && i + 1 < args.size() )
    {
      try
      {
        stay_duration = std::stoi( args[++i] );
      }
      catch ( ... )
      {
        std::cerr << "Error: Invalid duration value: " << args[i] << std::endl;
        return false;
      }
    }
  }
  if ( id < 0 )
  {
    std::cerr << "Error: Missing or invalid toast ID" << std::endl;
    print_help();
    return false;
  }
  if ( !is_close && stay_duration == -999 )
  {
    std::cerr << "Error: No action specified for toast" << std::endl;
    print_help();
    return false;
  }
  request["jsonrpc"] = "2.0";
  request["id"] = 1;
  if ( is_close )
  {
    request["method"] = "closeToast";
    request["params"] = { { "id", std::to_string( id ) } };
  }
  else
  {
    request["method"] = "resetToastDuration";
    request["params"] = { { "id", std::to_string( id ) }, { "duration", std::to_string( stay_duration ) } };
  }
  return true;
}
bool process_toast_all_command( const std::vector<std::string>& args, json& request )
{
  bool is_close = false;
  int stay_duration = -999;
  for ( size_t i = 2; i < args.size(); i++ )
  {
    if ( args[i] == "-close" )
    {
      is_close = true;
    }
    else if ( args[i] == "-stay" && i + 1 < args.size() )
    {
      try
      {
        stay_duration = std::stoi( args[++i] );
      }
      catch ( ... )
      {
        std::cerr << "Error: Invalid duration value: " << args[i] << std::endl;
        return false;
      }
    }
  }
  if ( !is_close && stay_duration == -999 )
  {
    std::cerr << "Error: No action specified for all toasts" << std::endl;
    print_help();
    return false;
  }
  request["jsonrpc"] = "2.0";
  request["id"] = 1;
  if ( is_close )
  {
    request["method"] = "closeAllToasts";
  }
  else
  {
    request["method"] = "resetAllToastDurations";
    request["params"] = { { "duration", std::to_string( stay_duration ) } };
  }
  return true;
}
bool send_request( const json& request, json& response )
{
  WSADATA wsaData;
  if ( WSAStartup( MAKEWORD( 2, 2 ), &wsaData ) != 0 )
  {
    std::cerr << "WSAStartup failed" << std::endl;
    return false;
  }
  SOCKET sock = socket( AF_INET, SOCK_STREAM, IPPROTO_TCP );
  if ( sock == INVALID_SOCKET )
  {
    std::cerr << "socket() failed" << std::endl;
    WSACleanup();
    return false;
  }
  sockaddr_in addr = {};
  addr.sin_family = AF_INET;
  inet_pton( AF_INET, ToastConst::SERVER_ADDR, &addr.sin_addr );
  addr.sin_port = htons( ToastConst::SERVER_PORT );
  if ( connect( sock, ( sockaddr* )&addr, sizeof( addr ) ) == SOCKET_ERROR )
  {
    std::cerr << "connect() failed" << std::endl;
    closesocket( sock );
    WSACleanup();
    return false;
  }
  std::string req = request.dump();
  uint32_t len = ( uint32_t )req.size();
  uint32_t len_net = htonl( len );
  if ( send( sock, ( const char* )&len_net, 4, 0 ) != 4 )
  {
    std::cerr << "send(length) failed" << std::endl;
    closesocket( sock );
    WSACleanup();
    return false;
  }
  int sent = send( sock, req.c_str(), ( int )req.size(), 0 );
  if ( sent != ( int )req.size() )
  {
    std::cerr << "send(data) failed" << std::endl;
    closesocket( sock );
    WSACleanup();
    return false;
  }
  uint32_t resp_len_net = 0;
  int recvd = recv( sock, ( char* )&resp_len_net, 4, MSG_WAITALL );
  if ( recvd != 4 )
  {
    std::cerr << "recv(resp length) failed" << std::endl;
    closesocket( sock );
    WSACleanup();
    return false;
  }
  uint32_t resp_len = ntohl( resp_len_net );
  std::string resp_data( resp_len, '\0' );
  int total = 0;
  while ( total < ( int )resp_len )
  {
    int got = recv( sock, &resp_data[total], resp_len - total, 0 );
    if ( got <= 0 )
    {
      std::cerr << "recv(resp data) failed" << std::endl;
      closesocket( sock );
      WSACleanup();
      return false;
    }
    total += got;
  }
  try
  {
    response = json::parse( resp_data );
  }
  catch ( ... )
  {
    closesocket( sock );
    WSACleanup();
    return false;
  }
  closesocket( sock );
  WSACleanup();
  return true;
}
bool is_daemon_running()
{
  HANDLE mutex = OpenMutex( SYNCHRONIZE, FALSE, StringUtil::to_wstring( ToastConst::MUTEX_NAME ).c_str() );
  if ( mutex == NULL )
  {
    return false;
  }
  CloseHandle( mutex );
  return true;
}
bool start_daemon()
{
  TCHAR module_path[MAX_PATH] = { 0 };
  if ( GetModuleFileName( NULL, module_path, MAX_PATH ) == 0 )
  {
    std::cerr << "Failed to get module path: " << get_last_error_message() << std::endl;
    return false;
  }
  std::wstring path = module_path;
  size_t last_slash = path.find_last_of( L"\\/" );
  if ( last_slash != std::wstring::npos )
  {
    path = path.substr( 0, last_slash + 1 ) + L"toast-daemon.exe";
  }
  else
  {
    path = L"toast-daemon.exe";
  }
  STARTUPINFO si = { 0 };
  PROCESS_INFORMATION pi = { 0 };
  si.cb = sizeof( STARTUPINFO );
  si.dwFlags = STARTF_USESHOWWINDOW;
  si.wShowWindow = SW_HIDE;
  ::BOOL created = CreateProcess( path.c_str(), NULL, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi );
  if ( !created )
  {
    std::cerr << "Failed to start daemon: " << get_last_error_message() << std::endl;
    return false;
  }
  CloseHandle( pi.hProcess );
  CloseHandle( pi.hThread );
  Sleep( 500 );
  return is_daemon_running();
}
bool ensure_daemon_running()
{
  if ( is_daemon_running() )
  {
    return true;
  }
  return start_daemon();
}
int main( int argc, char* argv[] )
{
  try
  {
    std::vector<std::string> args;
    for ( int i = 0; i < argc; i++ )
    {
      args.push_back( argv[i] );
    }
    if ( args.size() < 2 )
    {
      print_help();
      return 1;
    }
    std::string command = args[1];
    json request;
    bool command_valid = false;
    if ( command == "--new" )
    {
      command_valid = process_new_command( args, request );
    }
    else if ( command == "--toast" )
    {
      command_valid = process_toast_command( args, request );
    }
    else if ( command == "--toast-all" )
    {
      command_valid = process_toast_all_command( args, request );
    }
    else if ( command == "--help" || command == "-h" )
    {
      print_help();
      return 0;
    }
    else
    {
      std::cerr << "Unknown command: " << command << std::endl;
      print_help();
      return 1;
    }
    if ( !command_valid )
    {
      return 1;
    }
    if ( !ensure_daemon_running() )
    {
      std::cerr << "Failed to ensure daemon is running" << std::endl;
      return 1;
    }
    json response;
    if ( !send_request( request, response ) )
    {
      std::cerr << "Failed to send request to daemon" << std::endl;
      return 1;
    }
    if ( response.contains( "error" ) )
    {
      std::cerr << "Error: " << response["error"]["message"].get<std::string>() << std::endl;
      return 1;
    }
    return 0;
  }
  catch ( const std::exception& ex )
  {
    std::cerr << "Error: " << ex.what() << std::endl;
    return 1;
  }
}
