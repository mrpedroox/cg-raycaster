#include "cg/camera/Camera.h"

#include <cmath>
#include <stdexcept>

namespace cg {

namespace {

Vec3 rotateAroundAxis(const Vec3& v, const Vec3& unitAxis, double radians) {
    const double c = std::cos(radians);
    const double s = std::sin(radians);
    return v * c + cross(unitAxis, v) * s + unitAxis * (dot(unitAxis, v) * (1.0 - c));
}

} // namespace

Camera::Camera() {
    setLookAt(Point3(6.0, 5.0, 12.0), Point3(6.0, 3.0, 5.0), Point3(6.0, 6.0, 12.0));
}

void Camera::setLookAt(const Point3& eye, const Point3& at, const Point3& upPoint) {
    const Vec3 viewBack = eye - at;
    if (viewBack.lengthSquared() <= 1e-12) {
        throw std::invalid_argument("Camera::setLookAt: eye and at must not coincide");
    }

    const Vec3 vUp = upPoint - eye;
    const Vec3 kc  = viewBack.normalized();
    const Vec3 rawRight = cross(vUp, kc);
    if (rawRight.lengthSquared() <= 1e-12) {
        throw std::invalid_argument("Camera::setLookAt: (upPoint - eye) is collinear with view axis");
    }

    m_eye     = eye;
    m_at      = at;
    m_upPoint = upPoint;
    m_kc      = kc;
    m_ic      = rawRight.normalized();
    m_jc      = cross(m_kc, m_ic).normalized();
}

void Camera::setLookAtWithUpVector(const Point3& eye, const Point3& at, const Vec3& upVector) {
    setLookAt(eye, at, eye + upVector);
}

void Camera::setWindow(double focalDistance, double xmin, double xmax, double ymin, double ymax) {
    if (focalDistance <= 0.0) {
        throw std::invalid_argument("Camera::setWindow: focalDistance must be positive");
    }
    if (xmax <= xmin || ymax <= ymin) {
        throw std::invalid_argument("Camera::setWindow: invalid window bounds");
    }
    m_focalDistance = focalDistance;
    m_xmin          = xmin;
    m_xmax          = xmax;
    m_ymin          = ymin;
    m_ymax          = ymax;
}

void Camera::setProjection(ProjectionType type) {
    m_projection = type;
}

void Camera::setObliqueParams(double scaleL, double angleRad) {
    m_obliqueScaleL   = scaleL;
    m_obliqueAngleRad = angleRad;
}

void Camera::zoom(double factor) {
    if (factor <= 0.0) {
        throw std::invalid_argument("Camera::zoom: factor must be positive");
    }
    const double cx = 0.5 * (m_xmin + m_xmax);
    const double cy = 0.5 * (m_ymin + m_ymax);
    const double halfW = 0.5 * (m_xmax - m_xmin) / factor;
    const double halfH = 0.5 * (m_ymax - m_ymin) / factor;
    m_xmin = cx - halfW;
    m_xmax = cx + halfW;
    m_ymin = cy - halfH;
    m_ymax = cy + halfH;
}

void Camera::moveLocal(double dRight, double dUp, double dForward) {
    const Vec3 delta = m_ic * dRight + m_jc * dUp + (-m_kc) * dForward;
    m_eye            = m_eye + delta;
    m_at             = m_at + delta;
    m_upPoint        = m_upPoint + delta;
}

void Camera::pitch(double radians) {
    double dist = (m_eye - m_at).length();
    if (dist <= 1e-9) {
        dist = 1.0;
    }
    m_jc      = rotateAroundAxis(m_jc, m_ic, radians).normalized();
    m_kc      = cross(m_ic, m_jc).normalized();
    m_jc      = cross(m_kc, m_ic).normalized();
    m_at      = m_eye - m_kc * dist;
    m_upPoint = m_eye + m_jc;
}

void Camera::yaw(double radians) {
    double dist = (m_eye - m_at).length();
    if (dist <= 1e-9) {
        dist = 1.0;
    }
    m_ic      = rotateAroundAxis(m_ic, m_jc, radians).normalized();
    m_kc      = cross(m_ic, m_jc).normalized();
    m_ic      = cross(m_jc, m_kc).normalized();
    m_at      = m_eye - m_kc * dist;
    m_upPoint = m_eye + m_jc;
}

void Camera::roll(double radians) {
    const Vec3 forward = (-m_kc).normalized();
    m_ic               = rotateAroundAxis(m_ic, forward, radians).normalized();
    m_jc               = cross(m_kc, m_ic).normalized();
    m_ic               = cross(m_jc, m_kc).normalized();
    m_upPoint          = m_eye + m_jc;
}

Ray Camera::generateRay(double pixelX, double pixelY, int imageWidth, int imageHeight) const {
    const double u = pixelX / static_cast<double>(imageWidth);
    const double v = pixelY / static_cast<double>(imageHeight);

    const double xc = m_xmin + u * (m_xmax - m_xmin);
    const double yc = m_ymax - v * (m_ymax - m_ymin);

    if (m_projection == ProjectionType::Perspective) {
        const Vec3 dir = (m_ic * xc + m_jc * yc - m_kc * m_focalDistance).normalized();
        return Ray(m_eye, dir);
    }

    const Point3 origin = m_eye + m_ic * xc + m_jc * yc;
    if (m_projection == ProjectionType::Orthographic) {
        return Ray(origin, -m_kc);
    }

    // ProjectionType::Oblique (Cavalier L=1.0 / Cabinet L=0.5)
    const double sx  = m_obliqueScaleL * std::cos(m_obliqueAngleRad);
    const double sy  = m_obliqueScaleL * std::sin(m_obliqueAngleRad);
    const Vec3   dir = (-m_kc - m_ic * sx - m_jc * sy).normalized();
    return Ray(origin, dir);
}

bool Camera::projectPoint(const Point3& worldPoint,
                          int imageWidth,
                          int imageHeight,
                          double& outPixelX,
                          double& outPixelY) const {
    if (imageWidth <= 0 || imageHeight <= 0) {
        return false;
    }

    const Vec3   delta  = worldPoint - m_eye;
    const double xCam   = dot(delta, m_ic);
    const double yCam   = dot(delta, m_jc);
    const double zFront = -dot(delta, m_kc);

    if (zFront <= 1e-4) {
        return false;
    }

    double xc = 0.0;
    double yc = 0.0;
    if (m_projection == ProjectionType::Perspective) {
        xc = (m_focalDistance * xCam) / zFront;
        yc = (m_focalDistance * yCam) / zFront;
    } else if (m_projection == ProjectionType::Orthographic) {
        xc = xCam;
        yc = yCam;
    } else {
        const double sx = m_obliqueScaleL * std::cos(m_obliqueAngleRad);
        const double sy = m_obliqueScaleL * std::sin(m_obliqueAngleRad);
        xc              = xCam + zFront * sx;
        yc              = yCam + zFront * sy;
    }

    const double u = (xc - m_xmin) / (m_xmax - m_xmin);
    const double v = (m_ymax - yc) / (m_ymax - m_ymin);
    outPixelX      = u * static_cast<double>(imageWidth);
    outPixelY      = v * static_cast<double>(imageHeight);
    return true;
}

} // namespace cg
