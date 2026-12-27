// Emacs style mode select   -*- C++ -*-
//-----------------------------------------------------------------------------
//
// Copyright(C) 2012 James Haley
//
// This program is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation; either version 2 of the License, or
// (at your option) any later version.
// 
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
// 
// You should have received a copy of the GNU General Public License
// along with this program; if not, write to the Free Software
// Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
//
//-----------------------------------------------------------------------------
//
// DESCRIPTION:
//
// Win32/SDL_mixer MIDI RPC Server
//
// Riceve i comandi dal gioco tramite RPC. Essendo un programma a parte ha un volume
// tutto suo anche da Windows Vista in poi, dove lo stesso programma non puo' 
// dare volumi diversi
// ai suoi vari suoni.
//
// Seriously, how did they screw up something so fundamental?
//
//-----------------------------------------------------------------------------

#include <windows.h>
#include <stdlib.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_mixer.h>
#include "midiproc.h"

// Musica che sta suonando adesso
static Mix_Music *music = NULL;
static SDL_RWops *rw    = NULL;

static void UnregisterSong();

//=============================================================================
//
// Gestione della memoria per le chiamate RPC
//

void __RPC_FAR * __RPC_USER midl_user_allocate(size_t size)
{
   return malloc(size);
}

void __RPC_USER midl_user_free(void __RPC_FAR *p)
{
   free(p);
}

//=============================================================================
//
// Parte che usa SDL_mixer
//

//
// InitSDL
//
// Avvia SDL e SDL_mixer.
//
static bool InitSDL()
{
   if(SDL_Init(SDL_INIT_AUDIO) == -1)
      return false;

   if(Mix_OpenAudio(44100, MIX_DEFAULT_FORMAT, 2, 2048) < 0)
      return false;

   return true;
}

//
// RegisterSong
//
static void RegisterSong(void *data, size_t size)
{
   if(music)
      UnregisterSong();

   rw    = SDL_RWFromMem(data, size);
   music = Mix_LoadMUS_RW(rw, 0);
}

//
// StartSong
//
static void StartSong(bool loop)
{
   if(music)
      Mix_PlayMusic(music, loop ? -1 : 0);
}

//
// SetVolume
//
static void SetVolume(int volume)
{
   Mix_VolumeMusic(volume);
}

static int paused_midi_volume;

//
// PauseSong
//
static void PauseSong()
{
   paused_midi_volume = Mix_VolumeMusic(-1);
   Mix_VolumeMusic(0);
}

//
// ResumeSong
//
static void ResumeSong()
{
   Mix_VolumeMusic(paused_midi_volume);
}

//
// StopSong
//
static void StopSong()
{
   if(music)
      Mix_HaltMusic();
}

//
// UnregisterSong
//
static void UnregisterSong()
{
   if(!music)
      return;

   StopSong();
   Mix_FreeMusic(music);
   rw    = NULL;
   music = NULL;
}

//
// ShutdownSDL
//
static void ShutdownSDL()
{
   UnregisterSong();
   Mix_CloseAudio();
   SDL_Quit();
}

//=============================================================================
//
// Memoria della canzone
//
// Il gioco manda la musica MIDI a pezzi di grandezza fissa,
// finche' non e' arrivata tutta.
//

typedef unsigned char midibyte;

// Raccoglie i dati della musica MIDI che arrivano a pezzi dal gioco
class SongBuffer
{
protected:
   midibyte *buffer;    // dati arrivati finora
   size_t    size;      // quanti sono
   size_t    allocated; // memoria presa (almeno size)

   static const int defaultSize = 128*1024; // 128 KB

public:
   // Costruttore
   // Parte con 128 KB vuoti.
   SongBuffer()
   {
      buffer = static_cast<midibyte *>(calloc(1, defaultSize));
      size = 0;
      allocated = defaultSize;
   }

   // Distruttore.
   // Libera la memoria.
   ~SongBuffer()
   {
      if(buffer)
      {
         free(buffer);
         buffer = NULL;
         size = allocated = 0;
      }
   }

   //
   // addChunk
   //
   // Aggiunge un pezzo di musica MIDI.
   //
   void addChunk(midibyte *data, size_t newsize)
   {
      if(size + newsize > allocated)
      {
         allocated += newsize * 2;
         buffer = static_cast<midibyte *>(realloc(buffer, allocated));
      }

      memcpy(buffer + size, data, newsize);
      size += newsize;
   }

   // Lettura dei dati

   midibyte *getBuffer() const { return buffer; }
   size_t    getSize()   const { return size;   }
};

static SongBuffer *song;

//=============================================================================
//
// Funzioni chiamate dal gioco
//

//
// MidiRPC_PrepareNewSong
//
// Si prepara a ricevere una canzone nuova.
//
void MidiRPC_PrepareNewSong()
{
   // Ferma e libera quello che sta suonando
   UnregisterSong();

   // libera la canzone di prima
   delete song;

   // prepara lo spazio per quella nuova
   song = new SongBuffer();
}

//
// MidiRPC_AddChunk
//
// Aggiunge un pezzo alla canzone.
//
void MidiRPC_AddChunk(unsigned int count, byte *pBuf)
{
   song->addChunk(pBuf, static_cast<size_t>(count));
}

//
// MidiRPC_PlaySong
//
// Comincia a suonare.
//
void MidiRPC_PlaySong(boolean looping)
{
   RegisterSong(song->getBuffer(), song->getSize());
   StartSong(!!looping);
}

//
// MidiRPC_StopSong
//
// Ferma la canzone.
//
void MidiRPC_StopSong()
{
   StopSong();
}

//
// MidiRPC_ChangeVolume
//
// Cambia il volume.
//
void MidiRPC_ChangeVolume(int volume)
{
   SetVolume(volume);
}

//
// MidiRPC_PauseSong
//
// Mette in pausa.
//
void MidiRPC_PauseSong()
{
   PauseSong();
}

//
// MidiRPC_ResumeSong
//
// Riprende dopo la pausa.
//
void MidiRPC_ResumeSong()
{
   ResumeSong();
}

//
// MidiRPC_StopServer
//
// Ferma il server RPC, cosi' il programma si puo' chiudere.
//
void MidiRPC_StopServer()
{
   // Chiude le cose di questo programma
   ShutdownSDL();
   delete song;
   song = NULL;

   // Ferma il server RPC
   RpcMgmtStopServerListening(NULL);
}

//
// Avvio del server RPC
//
static bool MidiRPC_InitServer()
{
   RPC_STATUS status;

   // Prepara il protocollo RPC
   status = 
      RpcServerUseProtseqEp
      (
         (RPC_CSTR)("ncalrpc"),
         RPC_C_PROTSEQ_MAX_REQS_DEFAULT,
         (RPC_CSTR)("2d4dc2f9-ce90-4080-8a00-1cb819086970"),
         NULL
      );

   if(status)
      return false;

   // Registra il server
   status = RpcServerRegisterIf(MidiRPC_v1_0_s_ifspec, NULL, NULL);

   if(status)
      return false;

   // Si mette in ascolto
   status = RpcServerListen(1, RPC_C_LISTEN_MAX_CALLS_DEFAULT, FALSE);

   return !status;
}

//=============================================================================
//
// Programma principale
//

//
// WinMain
//
// Il programma parte da qui.
//
int APIENTRY WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, 
                     LPSTR lpCmdLine, int nCmdShow)
{
   // Avvia SDL
   if(!InitSDL())
      return -1;

   // Avvia il server RPC
   if(!MidiRPC_InitServer())
      return -1;

   return 0;
}

// Fine

