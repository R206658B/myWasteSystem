import { NextRequest, NextResponse } from 'next/server';

// Mock admin credentials (in production, use a real database)
const ADMIN_CREDENTIALS = {
  email: 'admin@waste.local.co.zw',
  password: 'admin123',
  adminName: 'Charles Mupemhi',
};

export async function POST(request: NextRequest) {
  try {
    const body = await request.json();
    const { email, password } = body;

    console.log('[AUTH] Login attempt:', { email });

    // Validate input
    if (!email || !password) {
      console.log('[AUTH] Missing credentials');
      return NextResponse.json(
        { message: 'Email and password are required' },
        { status: 400 }
      );
    }

    // Check credentials (in production, hash and verify properly)
    if (email === ADMIN_CREDENTIALS.email && password === ADMIN_CREDENTIALS.password) {
      // Generate a simple token (in production, use JWT)
      const token = Buffer.from(`${email}:${Date.now()}`).toString('base64');

      console.log('[AUTH] Login successful for:', email);

      // Create response with token in cookie
      const response = NextResponse.json(
        {
          message: 'Login successful',
          token,
          adminName: ADMIN_CREDENTIALS.adminName,
          email: ADMIN_CREDENTIALS.email,
          success: true,
        },
        { status: 200 }
      );

      // Set authentication cookie
      response.cookies.set('authToken', token, {
        httpOnly: false,
        secure: false,
        sameSite: 'lax',
        maxAge: 60 * 60 * 24 * 7,
        path: '/',
      });

      response.cookies.set('adminName', ADMIN_CREDENTIALS.adminName, {
        httpOnly: false,
        secure: false,
        sameSite: 'lax',
        maxAge: 60 * 60 * 24 * 7,
        path: '/',
      });

      return response;
    }

    // Invalid credentials
    console.log('[AUTH] Invalid credentials for:', email);
    return NextResponse.json(
      { message: 'Invalid email or password' },
      { status: 401 }
    );
  } catch (error) {
    console.error('[AUTH] Login error:', error);
    return NextResponse.json(
      { message: 'An error occurred during login' },
      { status: 500 }
    );
  }
}
