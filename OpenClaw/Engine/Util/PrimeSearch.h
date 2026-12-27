#ifndef __PRIME_SEARCH_H__
#define __PRIME_SEARCH_H__

//========================================================================
// PrimeSearch.h -  passa una volta sola, in ordine sparso, su un insieme di elementi
//
// (c) Copyright 2012 Michael L. McShaffry and David Graham
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU Lesser GPL v3
// as published by the Free Software Foundation.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See 
// http://www.gnu.org/licenses/lgpl-3.0.txt for more details.
//
// You should have received a copy of the GNU Lesser GPL v3
// along with this program; if not, write to the Free Software
// Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
//
//========================================================================

/******************************************************************
Passa una volta sola da ogni elemento di un vettore, in un ordine
che sembra casuale.

Serve per esempio a oscurare lo schermo un punto alla volta.

Ecco come si farebbe:

void FadeToBlack(Screen *screen)
{
int w = screen.GetWidth();
int h = screen.GetHeight();

int pixels = w * h;

PrimeSearch search(pixels);

int p;

while((p=search.GetNext())!=-1)
{
int x = p % w;
int y = h / p;

screen.SetPixel(x, y, BLACK);

// in un gioco vero non si ridisegna a ogni punto
screen.Blit();
}
}


Per ricominciare dall'inizio si chiama Restart() oppure GetNext(true).

********************************************************************/

class PrimeSearch
{
    static int prime_array[];

    int skip;
    int currentPosition;
    int maxElements;
    int *currentPrime;
    int searches;

public:
    PrimeSearch(int elements);
    int GetNext(bool restart = false);
    bool Done() { return (searches == *currentPrime); }
    void Restart() { currentPosition = 0; searches = 0; }
};

#endif //__PRIME_SEARCH_H__