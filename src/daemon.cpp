#include "toast_manager.h"
int main( int argc, char* argv[] )
{
  ( void )argc;
  ( void )argv;
  {
    try
    {
      ToastManager manager;
      if ( !manager.start() )
      {
        return 0;
      }
      manager.run();
      return 0;
    }
    catch ( const std::exception& ex )
    {
      OutputDebugStringA( ( "Daemon error: " + std::string( ex.what() ) + "\n" ).c_str() );
      return 1;
    }
  }
}
