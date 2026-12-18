// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Chircoric

#ifndef CNAVE_H_INCLUDED
#define CNAVE_H_INCLUDED

#include "Globales.h"
#include "CLMAPA.h"
#include <cmath>

class CNave {
private:
    NodoSector* ubicacionActual;
    float yaw, pitch, roll;
    float velocidad;

public:
    CNave() : ubicacionActual(nullptr), yaw(0), pitch(0), roll(0), velocidad(0) {}

    // --- MANEJO DE UBICACIÓN (NODOS) ---
    void SetUbicacion(NodoSector* nuevoSector) {
        ubicacionActual = nuevoSector;
        velocidad = 0;
    }

    NodoSector* GetUbicacion() const { return ubicacionActual; }

    // --- CORREGIDO: Adaptado a la nueva struct PosicionNave ---
    PosicionNave GetPosicion() const {
        PosicionNave p;
        if(ubicacionActual) {
            p.x = ubicacionActual->x;
            p.y = ubicacionActual->y;
            p.z = ubicacionActual->z;
        } else {
            p.x = 0; p.y = 0; p.z = 0;
        }
        // Usamos las variables 3D reales
        p.yaw = yaw;
        p.pitch = pitch;
        return p;
    }

    // --- ROTACIÓN Y CÁMARA ---
    float GetYaw() const { return yaw; }
    float GetPitch() const { return pitch; }
    float GetRoll() const { return roll; }

    void RotarYaw(float delta) { yaw += delta; }
    void RotarPitch(float delta) { pitch += delta; }
    void RotarRoll(float delta) { roll += delta; }

    void Acelerar(float delta) {
        velocidad += delta;
        if(velocidad > 1.0f) velocidad = 1.0f;
        if(velocidad < 0.0f) velocidad = 0.0f;
    }

    void ActualizarFisica() {
        // Movimiento local si fuera necesario
    }

    // --- LÓGICA DE VIAJE ---
    bool ViajarA(NodoSector* dest) {
        if(!ubicacionActual) return false;

        bool conectado = false;
        for(auto v : ubicacionActual->conexiones) {
            if(v == dest) { conectado = true; break; }
        }

        if(conectado) {
            SetUbicacion(dest);
            return true;
        }
        return false;
    }

    // Helper para GRAFICOS
    void GetPosicionAbsoluta(float &x, float &y, float &z) const {
        if(ubicacionActual) {
            x = ubicacionActual->x;
            y = ubicacionActual->y;
            z = ubicacionActual->z;
        } else { x=0; y=0; z=0; }
    }
};

#endif // CNAVE_H_INCLUDED
