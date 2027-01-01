#pragma once

#include <array>
#include <cmath>

namespace FMath
{
	struct Vector3 { float x = 0, y = 0, z = 0; };
	struct Vector4 { float x = 0, y = 0, z = 0, w = 0; };
	// Row-major storage, row vectors, left-handed coordinates; translation is row 4.
	struct Matrix4 { std::array<float, 16> m{}; };

	inline Matrix4 Identity()
	{
		Matrix4 r{}; r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.0f; return r;
	}
	inline Matrix4 Multiply(const Matrix4& a, const Matrix4& b)
	{
		Matrix4 r{};
		for (int i = 0; i < 4; ++i) for (int j = 0; j < 4; ++j)
			for (int k = 0; k < 4; ++k) r.m[i * 4 + j] += a.m[i * 4 + k] * b.m[k * 4 + j];
		return r;
	}
	inline Matrix4 Scaling(Vector3 s)
	{ Matrix4 r = Identity(); r.m[0] = s.x; r.m[5] = s.y; r.m[10] = s.z; return r; }
	inline Matrix4 Translation(Vector3 p)
	{ Matrix4 r = Identity(); r.m[12] = p.x; r.m[13] = p.y; r.m[14] = p.z; return r; }
	inline Matrix4 RotationRollPitchYaw(float pitch, float yaw, float roll)
	{
		const float cp=std::cos(pitch), sp=std::sin(pitch), cy=std::cos(yaw), sy=std::sin(yaw), cr=std::cos(roll), sr=std::sin(roll);
		Matrix4 r = Identity();
		r.m[0]=cy*cr+sy*sp*sr; r.m[1]=sr*cp; r.m[2]=-sy*cr+cy*sp*sr;
		r.m[4]=-cy*sr+sy*sp*cr; r.m[5]=cr*cp; r.m[6]=sr*sy+cy*sp*cr;
		r.m[8]=sy*cp; r.m[9]=-sp; r.m[10]=cy*cp; return r;
	}
	inline Matrix4 LookToLH(Vector3 p, Vector3 f, Vector3 up)
	{
		const auto norm=[](Vector3 v){ float l=std::sqrt(v.x*v.x+v.y*v.y+v.z*v.z); return Vector3{v.x/l,v.y/l,v.z/l}; };
		const auto cross=[](Vector3 a,Vector3 b){return Vector3{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};};
		const Vector3 z=norm(f), x=norm(cross(up,z)), y=cross(z,x); Matrix4 r{};
		r.m[0]=x.x; r.m[1]=y.x; r.m[2]=z.x; r.m[4]=x.y; r.m[5]=y.y; r.m[6]=z.y; r.m[8]=x.z; r.m[9]=y.z; r.m[10]=z.z;
		r.m[12]=-(x.x*p.x+x.y*p.y+x.z*p.z); r.m[13]=-(y.x*p.x+y.y*p.y+y.z*p.z); r.m[14]=-(z.x*p.x+z.y*p.y+z.z*p.z); r.m[15]=1; return r;
	}
	inline Matrix4 PerspectiveFovLH(float fov, float aspect, float nearZ, float farZ)
	{
		Matrix4 r{}; const float y=1.0f/std::tan(fov*0.5f), x=y/aspect; r.m[0]=x; r.m[5]=y; r.m[10]=farZ/(farZ-nearZ); r.m[11]=1; r.m[14]=-nearZ*farZ/(farZ-nearZ); return r;
	}
}
