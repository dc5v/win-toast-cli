#include "toast_manager.h"
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment( lib, "ws2_32.lib" )
JsonRpcRequest JsonRpcRequest::parse( const std::string& json_str )
{
  JsonRpcRequest request;
  try
  {
    json j = json::parse( json_str );
    if ( j.contains( "method" ) && j.at( "method" ).is_string() )
    {
      request.method = j.at( "method" ).get<std::string>();
    }
    if ( j.contains( "id" ) )
    {
      if ( j.at( "id" ).is_number() )
      {
        request.id = j.at( "id" ).get<int>();
      }
      else if ( j.at( "id" ).is_string() )
      {
        request.id = std::stoi( j.at( "id" ).get<std::string>() );
      }
    }
    if ( j.contains( "params" ) && j.at( "params" ).is_object() )
    {
      for ( auto& [key, value] : j.at( "params" ).items() )
      {
        if ( value.is_string() )
        {
          request.params[key] = value.get<std::string>();
        }
        else
        {
          request.params[key] = value.dump();
        }
      }
    }
  }
  catch ( const json::exception& ex )
  {
    throw std::runtime_error( "JSON parse error: " + std::string( ex.what() ) );
  }
  return request;
}
std::string JsonRpcResponse::to_json() const
{
  json j;
  j["jsonrpc"] = "2.0";
  j["id"] = id;
  if ( success )
  {
    j["result"] = result;
  }
  else
  {
    j["error"] = { { "code", -32000 }, { "message", error } };
  }
  return j.dump();
}
JsonRpcResponse JsonRpcResponse::ok( int id, const std::string& result )
{
  JsonRpcResponse response;
  response.id = id;
  response.success = true;
  response.result = result;
  return response;
}
JsonRpcResponse JsonRpcResponse::fail( int id, const std::string& error )
{
  JsonRpcResponse response;
  response.id = id;
  response.success = false;
  response.error = error;
  return response;
}
ToastManager::ToastManager() : m_pipe( INVALID_HANDLE_VALUE ), m_running( false ), m_idle_seconds( 0 ), m_mutex( NULL ), m_last_client( INVALID_HANDLE_VALUE )
{
  m_gdi_initializer = std::make_unique<GdiPlusInit>();
}
ToastManager::~ToastManager()
{
  stop();
  close_all_messages();
  if ( m_mutex )
  {
    CloseHandle( m_mutex );
    m_mutex = NULL;
  }
}
HWND g_main_hwnd = NULL;
void ToastManager::run()
{
  OutputDebugStringA( "[toast-daemon] ToastManager::run() 진입\n" );
  WNDCLASS wc = { 0 };
  wc.lpfnWndProc = DefWindowProc;
  wc.hInstance = GetModuleHandle( NULL );
  wc.lpszClassName = L"ToastMainMsgWindow";
  RegisterClass( &wc );
  g_main_hwnd = CreateWindow( L"ToastMainMsgWindow", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, GetModuleHandle( NULL ), NULL );
  MSG msg;
  UINT_PTR timer_id = SetTimer( NULL, 0, 1000, NULL );
  while ( m_running.load() )
  {
    while ( PeekMessage( &msg, NULL, 0, 0, PM_REMOVE ) )
    {
      if ( msg.message == WM_TIMER )
      {
        OutputDebugStringA( "[toast-daemon] WM_TIMER 메시지 처리\n" );
        update();
      }
      if ( msg.message == WM_APP + 1 )
      {
        ToastMessage* pMsg = reinterpret_cast<ToastMessage*>( msg.lParam );
        if ( pMsg )
        {
          add_message_internal( *pMsg );
          delete pMsg;
        }
        continue;
      }
      TranslateMessage( &msg );
      DispatchMessage( &msg );
    }
    Sleep( 10 );
  }
  OutputDebugStringA( "[toast-daemon] ToastManager::run() 루프 종료\n" );
  KillTimer( NULL, timer_id );
  if ( g_main_hwnd )
    DestroyWindow( g_main_hwnd );
}
bool ToastManager::add_message( const ToastMessage& msg )
{
  if ( GetCurrentThreadId() == GetWindowThreadProcessId( g_main_hwnd, NULL ) )
  {
    return add_message_internal( msg );
  }
  ToastMessage* pMsg = new ToastMessage( msg );
  if ( !PostMessage( g_main_hwnd, WM_APP + 1, 0, reinterpret_cast<LPARAM>( pMsg ) ) )
  {
    delete pMsg;
    return false;
  }
  return true;
}
bool ToastManager::add_message_internal( const ToastMessage& msg )
{
  OutputDebugStringA( "[toast-daemon] add_message_internal() 진입\n" );
  std::lock_guard<std::mutex> lock( m_windows_mutex );
  OutputDebugStringA( "[toast-daemon] add_message_internal() 락 획득\n" );
  if ( msg.id != 0 && m_windows.find( msg.id ) != m_windows.end() )
  {
    OutputDebugStringA( "[toast-daemon] add_message_internal() 기존 메시지 닫기\n" );
    m_windows.at( msg.id )->hide();
    m_windows.erase( msg.id );
  }
  try
  {
    OutputDebugStringA( "[toast-daemon] add_message_internal() ToastWindow 생성 시도\n" );
    auto window = std::make_unique<ToastWindow>( msg );
    OutputDebugStringA( "[toast-daemon] add_message_internal() ToastWindow 생성 성공\n" );
    POINT pos = calculate_position( msg.position, window->get_width(), window->get_height() );
    window->update_position( pos.x, pos.y );
    window->show();
    m_windows[msg.id] = std::move( window );
    recalculate_positions();
    OutputDebugStringA( "[toast-daemon] add_message_internal() 종료(성공)\n" );
    return true;
  }
  catch ( const std::exception& ex )
  {
    OutputDebugStringA( ( "[toast-daemon] Failed to add message: " + std::string( ex.what() ) + "\n" ).c_str() );
    return false;
  }
  OutputDebugStringA( "[toast-daemon] add_message_internal() 종료(실패)\n" );
  return false;
}
bool ToastManager::close_message( int id )
{
  std::lock_guard<std::mutex> lock( m_windows_mutex );
  auto it = m_windows.find( id );
  if ( it == m_windows.end() )
  {
    return false;
  }
  it->second->hide();
  m_windows.erase( it );
  recalculate_positions();
  return true;
}
bool ToastManager::reset_duration( int id, int new_duration )
{
  std::lock_guard<std::mutex> lock( m_windows_mutex );
  auto it = m_windows.find( id );
  if ( it == m_windows.end() )
  {
    return false;
  }
  it->second->reset_duration( new_duration );
  return true;
}
void ToastManager::close_all_messages()
{
  OutputDebugStringA( "[toast-daemon] close_all_messages() 진입\n" );
  std::lock_guard<std::mutex> lock( m_windows_mutex );
  for ( auto& pair : m_windows )
  {
    pair.second->hide();
  }
  m_windows.clear();
  OutputDebugStringA( "[toast-daemon] close_all_messages() 종료\n" );
}
void ToastManager::reset_all_durations( int new_duration )
{
  std::lock_guard<std::mutex> lock( m_windows_mutex );
  for ( auto& pair : m_windows )
  {
    pair.second->reset_duration( new_duration );
  }
}
void ToastManager::update()
{
  cleanup_expired();
}
void ToastManager::cleanup_expired()
{
  std::lock_guard<std::mutex> lock( m_windows_mutex );
  std::vector<int> expired_ids;
  for ( const auto& pair : m_windows )
  {
    if ( pair.second->is_expired() )
    {
      expired_ids.push_back( pair.first );
    }
  }
  for ( int id : expired_ids )
  {
    m_windows.at( id )->hide();
    m_windows.erase( id );
  }
  if ( !expired_ids.empty() )
  {
    recalculate_positions();
  }
}
bool ToastManager::has_active_messages() const
{
  std::lock_guard<std::mutex> lock( m_windows_mutex );
  return !m_windows.empty();
}
void ToastManager::recalculate_positions()
{
  int screen_width = GetSystemMetrics( SM_CXSCREEN );
  int screen_height = GetSystemMetrics( SM_CYSCREEN );
  ( void )screen_width;
  ( void )screen_height;
  std::map<int, std::vector<ToastWindow*>> position_windows;
  for ( auto& pair : m_windows )
  {
    int position = pair.second->get_position();
    position_windows[position].push_back( pair.second.get() );
  }
  for ( auto& position_pair : position_windows )
  {
    int position_code = position_pair.first;
    auto& windows = position_pair.second;
    std::sort( windows.begin(), windows.end(), []( const ToastWindow* a, const ToastWindow* b ) { return a->get_id() < b->get_id(); } );
    bool stack_downward = ( position_code == 1 || position_code == 2 );
    POINT base_pos = calculate_position( position_code, windows[0]->get_width(), windows[0]->get_height() );
    int offset = 0;
    for ( ToastWindow* window : windows )
    {
      int x = base_pos.x;
      int y = stack_downward ? base_pos.y + offset : base_pos.y - offset;
      window->update_position( x, y );
      offset += window->get_height() + ToastConst::TOAST_SPACING;
    }
  }
}
static RECT get_work_area_rect()
{
  RECT workArea = { 0, 0, 0, 0 };
  SystemParametersInfo( SPI_GETWORKAREA, 0, &workArea, 0 );
  return workArea;
}
POINT ToastManager::calculate_position( int position_code, int width, int height )
{
  RECT workArea = get_work_area_rect();
  POINT pos = { 0, 0 };
  const int margin = ToastConst::WINDOW_MARGIN;
  switch ( position_code )
  {
    case 1:
      pos.x = workArea.left + margin;
      pos.y = workArea.top + margin;
      break;
    case 2:
      pos.x = workArea.right - width - margin;
      pos.y = workArea.top + margin;
      break;
    case 3:
      pos.x = workArea.left + margin;
      pos.y = workArea.bottom - height - margin;
      break;
    case 4:
    default:
      pos.x = workArea.right - width - margin;
      pos.y = workArea.bottom - height - margin;
      break;
  }
  return pos;
}
bool ToastManager::start_server()
{
  if ( m_running.load() )
  {
    return true;
  }
  m_running.store( true );
  m_server_thread = std::thread( &ToastManager::server_thread, this );
  return true;
}
void ToastManager::stop_server()
{
  if ( !m_running.load() )
  {
    return;
  }
  m_running.store( false );
  if ( m_pipe != INVALID_HANDLE_VALUE )
  {
    closesocket( ( SOCKET )m_pipe );
    m_pipe = INVALID_HANDLE_VALUE;
  }
  WSACleanup();
  if ( m_server_thread.joinable() )
  {
    m_server_thread.join();
  }
}
bool ToastManager::create_pipe()
{
  if ( m_pipe != INVALID_HANDLE_VALUE )
    return true;
  WSADATA wsaData;
  if ( WSAStartup( MAKEWORD( 2, 2 ), &wsaData ) != 0 )
  {
    OutputDebugStringA( "[toast-daemon] WSAStartup failed\n" );
    return false;
  }
  SOCKET listen_sock = socket( AF_INET, SOCK_STREAM, IPPROTO_TCP );
  if ( listen_sock == INVALID_SOCKET )
  {
    OutputDebugStringA( "[toast-daemon] socket() failed\n" );
    return false;
  }
  sockaddr_in addr = {};
  addr.sin_family = AF_INET;
  inet_pton( AF_INET, ToastConst::SERVER_ADDR, &addr.sin_addr );
  addr.sin_port = htons( ToastConst::SERVER_PORT );
  if ( bind( listen_sock, ( sockaddr* )&addr, sizeof( addr ) ) == SOCKET_ERROR )
  {
    OutputDebugStringA( "[toast-daemon] bind() failed\n" );
    closesocket( listen_sock );
    return false;
  }
  if ( listen( listen_sock, SOMAXCONN ) == SOCKET_ERROR )
  {
    OutputDebugStringA( "[toast-daemon] listen() failed\n" );
    closesocket( listen_sock );
    return false;
  }
  m_pipe = ( HANDLE )listen_sock;
  OutputDebugStringA( "[toast-daemon] Socket server created\n" );
  return true;
}
bool ToastManager::wait_for_connection()
{
  return true;
}
bool ToastManager::read_request( std::string& )
{
  return true;
}
bool ToastManager::write_response( const std::string& )
{
  return true;
}
void ToastManager::server_thread()
{
  if ( !create_pipe() )
    return;
  SOCKET listen_sock = ( SOCKET )m_pipe;
  while ( m_running.load() )
  {
    SOCKET client_sock = accept( listen_sock, NULL, NULL );
    if ( client_sock == INVALID_SOCKET )
    {
      OutputDebugStringA( "[toast-daemon] accept() failed\n" );
      continue;
    }
    uint32_t req_len_net = 0;
    int recvd = recv( client_sock, ( char* )&req_len_net, 4, MSG_WAITALL );
    if ( recvd != 4 )
    {
      closesocket( client_sock );
      continue;
    }
    uint32_t req_len = ntohl( req_len_net );
    std::string req_data( req_len, '\0' );
    int total = 0;
    while ( total < ( int )req_len )
    {
      int got = recv( client_sock, &req_data[total], req_len - total, 0 );
      if ( got <= 0 )
      {
        closesocket( client_sock );
        total = -1;
        break;
      }
      total += got;
    }
    if ( total != ( int )req_len )
    {
      continue;
    }
    OutputDebugStringA( ( std::string( "[toast-daemon] 수신 JSON: " ) + req_data + "\n" ).c_str() );
    JsonRpcResponse response;
    try
    {
      JsonRpcRequest rpc_request = JsonRpcRequest::parse( req_data );
      OutputDebugStringA( ( std::string( "[toast-daemon] process_request() 진입: method=" ) + rpc_request.method + "\n" ).c_str() );
      response = process_request( rpc_request );
    }
    catch ( const std::exception& ex )
    {
      response = JsonRpcResponse::fail( 0, ex.what() );
    }
    std::string resp_json = response.to_json();
    uint32_t resp_len = ( uint32_t )resp_json.size();
    uint32_t resp_len_net = htonl( resp_len );
    send( client_sock, ( const char* )&resp_len_net, 4, 0 );
    int sent = 0, total_sent = 0;
    while ( total_sent < ( int )resp_len )
    {
      sent = send( client_sock, resp_json.c_str() + total_sent, resp_len - total_sent, 0 );
      if ( sent <= 0 )
        break;
      total_sent += sent;
    }
    closesocket( client_sock );
    m_last_client = INVALID_HANDLE_VALUE;
  }
  closesocket( listen_sock );
  m_pipe = INVALID_HANDLE_VALUE;
  WSACleanup();
}
JsonRpcResponse ToastManager::process_request( const JsonRpcRequest& request )
{
  OutputDebugStringA( ( std::string( "[toast-daemon] process_request() method=" ) + request.method + "\n" ).c_str() );
  if ( request.method == "newToast" )
  {
    ToastMessage msg;
    if ( request.params.count( "id" ) )
    {
      msg.id = std::stoi( request.params.at( "id" ) );
    }
    if ( msg.id == 0 )
    {
      static int unique_id = 1;
      msg.id = unique_id++;
    }
    if ( request.params.count( "id" ) )
    {
      try
      {
        msg.id = std::stoi( request.params.at( "id" ) );
      }
      catch ( const std::exception& e )
      {
        return JsonRpcResponse::fail( request.id, "Invalid ID parameter: " + std::string( e.what() ) );
      }
    }
    if ( request.params.count( "subject" ) )
    {
      msg.subject = request.params.at( "subject" );
    }
    if ( request.params.count( "message" ) )
    {
      msg.message = request.params.at( "message" );
    }
    if ( request.params.count( "text" ) )
    {
      msg.text = request.params.at( "text" );
      if ( msg.message.empty() && !msg.text.empty() )
      {
        msg.message = msg.text;
      }
    }
    if ( request.params.count( "bg_color" ) )
    {
      msg.bg_color = ColorUtil::hex_to_colorref_with_alpha( request.params.at( "bg_color" ) );
    }
    else
    {
      msg.bg_color = ToastConst::DEFAULT_BG_COLOR;
    }
    if ( request.params.count( "border_color" ) )
    {
      msg.border_color = ColorUtil::hex_to_colorref( request.params.at( "border_color" ) );
    }
    else
    {
      msg.border_color = ToastConst::DEFAULT_BORDER_COLOR;
    }
    if ( request.params.count( "text_color" ) )
    {
      msg.text_color = ColorUtil::hex_to_colorref( request.params.at( "text_color" ) );
      msg.subject_color = msg.text_color;
    }
    else
    {
      msg.text_color = ToastConst::DEFAULT_TEXT_COLOR;
      msg.subject_color = ToastConst::DEFAULT_TEXT_COLOR;
    }
    if ( request.params.count( "duration" ) )
    {
      try
      {
        msg.duration = std::stoi( request.params.at( "duration" ) );
        msg.is_persistent = ( msg.duration == -1 );
      }
      catch ( const std::exception& e )
      {
        return JsonRpcResponse::fail( request.id, "Invalid duration parameter: " + std::string( e.what() ) );
      }
    }
    if ( request.params.count( "position" ) )
    {
      try
      {
        msg.position = std::stoi( request.params.at( "position" ) );
        if ( msg.position < 1 || msg.position > 4 )
        {
          return JsonRpcResponse::fail( request.id, "Position must be between 1 and 4" );
        }
      }
      catch ( const std::exception& e )
      {
        return JsonRpcResponse::fail( request.id, "Invalid position parameter: " + std::string( e.what() ) );
      }
    }
    bool success = add_message( msg );
    if ( success )
    {
      OutputDebugStringA( "[toast-daemon] add_message() 성공\n" );
      return JsonRpcResponse::ok( request.id, "Toast added successfully" );
    }
    else
    {
      OutputDebugStringA( "[toast-daemon] add_message() 실패\n" );
      return JsonRpcResponse::fail( request.id, "Failed to add toast" );
    }
  }
  else if ( request.method == "closeToast" )
  {
    if ( !request.params.count( "id" ) )
    {
      return JsonRpcResponse::fail( request.id, "Missing required parameter: id" );
    }
    int toast_id;
    try
    {
      toast_id = std::stoi( request.params.at( "id" ) );
    }
    catch ( const std::exception& e )
    {
      return JsonRpcResponse::fail( request.id, "Invalid ID parameter: " + std::string( e.what() ) );
    }
    bool success = close_message( toast_id );
    if ( success )
    {
      return JsonRpcResponse::ok( request.id, "Toast closed successfully" );
    }
    else
    {
      return JsonRpcResponse::fail( request.id, "Failed to close toast" );
    }
  }
  else if ( request.method == "resetToastDuration" )
  {
    if ( !request.params.count( "id" ) )
    {
      return JsonRpcResponse::fail( request.id, "Missing required parameter: id" );
    }
    int toast_id;
    try
    {
      toast_id = std::stoi( request.params.at( "id" ) );
    }
    catch ( const std::exception& e )
    {
      return JsonRpcResponse::fail( request.id, "Invalid ID parameter: " + std::string( e.what() ) );
    }
    if ( !request.params.count( "duration" ) )
    {
      return JsonRpcResponse::fail( request.id, "Missing required parameter: duration" );
    }
    int duration;
    try
    {
      duration = std::stoi( request.params.at( "duration" ) );
    }
    catch ( const std::exception& e )
    {
      return JsonRpcResponse::fail( request.id, "Invalid duration parameter: " + std::string( e.what() ) );
    }
    bool success = reset_duration( toast_id, duration );
    if ( success )
    {
      return JsonRpcResponse::ok( request.id, "Toast duration reset successfully" );
    }
    else
    {
      return JsonRpcResponse::fail( request.id, "Failed to reset toast duration" );
    }
  }
  else if ( request.method == "closeAllToasts" )
  {
    close_all_messages();
    return JsonRpcResponse::ok( request.id, "All toasts closed successfully" );
  }
  else if ( request.method == "resetAllToastDurations" )
  {
    if ( !request.params.count( "duration" ) )
    {
      return JsonRpcResponse::fail( request.id, "Missing required parameter: duration" );
    }
    int duration;
    try
    {
      duration = std::stoi( request.params.at( "duration" ) );
    }
    catch ( const std::exception& e )
    {
      return JsonRpcResponse::fail( request.id, "Invalid duration parameter: " + std::string( e.what() ) );
    }
    reset_all_durations( duration );
    return JsonRpcResponse::ok( request.id, "All toast durations reset successfully" );
  }
  else
  {
    return JsonRpcResponse::fail( request.id, "Unknown method: " + request.method );
  }
}
bool ToastManager::start()
{
  if ( !ensure_singleton() )
  {
    return false;
  }
  if ( !start_server() )
  {
    return false;
  }
  m_running.store( true );
  return true;
}
void ToastManager::stop()
{
  OutputDebugStringA( "[toast-daemon] ToastManager::stop() 진입\n" );
  if ( !m_running.load() )
  {
    OutputDebugStringA( "[toast-daemon] stop: 이미 중지 상태\n" );
    return;
  }
  m_running.store( false );
  stop_server();
  close_all_messages();
  OutputDebugStringA( "[toast-daemon] ToastManager::stop() 종료\n" );
}
bool ToastManager::ensure_singleton()
{
  m_mutex = CreateMutex( NULL, TRUE, StringUtil::to_wstring( ToastConst::MUTEX_NAME ).c_str() );
  if ( m_mutex == NULL )
  {
    return false;
  }
  if ( GetLastError() == ERROR_ALREADY_EXISTS )
  {
    CloseHandle( m_mutex );
    m_mutex = NULL;
    return false;
  }
  return true;
}
