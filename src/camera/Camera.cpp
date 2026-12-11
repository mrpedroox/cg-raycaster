#include "cg/camera/Camera.h"

#include <stdexcept>

namespace cg {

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

    m_eye = eye;
    m_kc  = kc;
    m_ic  = rawRight.normalized();
    m_jc  = cross(m_kc, m_ic);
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
    // TODO(Membro C - M3): validar integração com GUI 6-DOF
    m_eye = m_eye + m_ic * dRight + m_jc * dUp + (-m_kc) * dForward;
}

void Camera::pitch(double) {
    // TODO(Membro C - M3): rotacionar (m_jc, m_kc) em torno de m_ic via Quaternion
    throw std::logic_error("Camera::pitch() not implemented yet (TODO M3 - Membro C)");
}

void Camera::yaw(double) {
    // TODO(Membro C - M3): rotacionar (m_ic, m_kc) em torno de m_jc via Quaternion
    throw std::logic_error("Camera::yaw() not implemented yet (TODO M3 - Membro C)");
}

void Camera::roll(double) {
    // TODO(Membro C - M3): rotacionar (m_ic, m_jc) em torno de -m_kc via Quaternion
    throw std::logic_error("Camera::roll() not implemented yet (TODO M3 - Membro C)");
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

    // TODO(Membro C - M3): implementar projeções Orthographic (+0.5) e Oblique (+0.5)
    throw std::logic_error("Camera::generateRay: Orthographic/Oblique not implemented yet (TODO M3 - Membro C)");
}

} // namespace cg
