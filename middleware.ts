import { NextRequest, NextResponse } from 'next/server';

export function middleware(request: NextRequest) {
  const pathname = request.nextUrl.pathname;

  console.log('[MIDDLEWARE] Checking auth for:', pathname);

  // Allow login page and API routes to be accessed without authentication
  if (pathname === '/login' || pathname.startsWith('/api/auth/')) {
    console.log('[MIDDLEWARE] Public route, allowing access');
    return NextResponse.next();
  }

  // Check if user has authentication token for dashboard routes
  if (pathname === '/' || pathname.startsWith('/dashboard')) {
    // Check both cookies and Authorization header
    const cookieToken = request.cookies.get('authToken')?.value;
    const headerToken = request.headers.get('authorization')?.replace('Bearer ', '');
    const token = cookieToken || headerToken;

    console.log('[MIDDLEWARE] Token check - Cookie:', !!cookieToken, 'Header:', !!headerToken);

    if (!token) {
      console.log('[MIDDLEWARE] No token found, redirecting to login');
      // Redirect to login if no token
      return NextResponse.redirect(new URL('/login', request.url));
    }

    console.log('[MIDDLEWARE] Token found, allowing access');
  }

  return NextResponse.next();
}

export const config = {
  matcher: ['/((?!.*\\..*|_next).*)', '/', '/(api|trpc)(.*)'],
};
