#pragma once
#include "toast_window.h"
struct JsonRpcRequest
{
  std::string method;
  int id;
  std::map<std::string, std::string> params;
  static JsonRpcRequest parse( const std::string& json_str );
};
struct JsonRpcResponse
{
  int id;
  bool success;
  std::string error;
  std::string result;
  std::string to_json() const;
  static JsonRpcResponse ok( int id, const std::string& result = "" );
  static JsonRpcResponse fail( int id, const std::string& error );
};
class ToastManager
{
public:
  ToastManager();
  ~ToastManager();
  bool add_message( const ToastMessage& msg );
  bool close_message( int id );
  bool reset_duration( int id, int new_duration );
  void close_all_messages();
  void reset_all_durations( int new_duration );
  void update();
  void cleanup_expired();
  bool has_active_messages() const;
  bool start_server();
  void stop_server();
  bool start();
  void run();
  void stop();
  bool add_message_internal( const ToastMessage& msg );

private:
  std::map<int, std::unique_ptr<ToastWindow>> m_windows;
  mutable std::mutex m_windows_mutex;
  std::unique_ptr<GdiPlusInit> m_gdi_initializer;
  HANDLE m_pipe;
  HANDLE m_last_client;
  std::thread m_server_thread;
  std::atomic<bool> m_running;
  std::atomic<int> m_idle_seconds;
  HANDLE m_mutex;
  void recalculate_positions();
  POINT calculate_position( int position_code, int width, int height );
  void server_thread();
  JsonRpcResponse process_request( const JsonRpcRequest& request );
  bool create_pipe();
  bool wait_for_connection();
  bool read_request( std::string& request );
  bool write_response( const std::string& response );
  void check_idle_timeout();
  bool ensure_singleton();
};
