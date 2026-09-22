#include "stdafx.h"
#include "PrototypeWorld.h"
#include <algorithm>
#include <cmath>

void PrototypeWorld::DressDistrictChunk(size_t index)
{
    const size_t lot=m_worldChunks[index].lot;
    const V center=m_planLots[lot].center;
    struct Site { V p; float angle,distance; ActorId road; };
    std::vector<Site> sites;
    for(size_t i=0;i<m_mainRoadCount;++i)
    {
        const auto& road=m_roads[i];
        const float dx=road.b.x-road.a.x,dz=road.b.z-road.a.z,length=std::hypot(dx,dz);
        if(length<.01f) continue;
        const float nx=-dz/length,nz=dx/length;
        const int samples=(std::max)(1,static_cast<int>(length/12.f));
        for(int k=0;k<samples;++k)
        {
            const float t=(k+.5f)/samples;
            const V middle={road.a.x+dx*t,0,road.a.z+dz*t};
            const float side=(center.x-middle.x)*nx+(center.z-middle.z)*nz>=0 ? 1.f : -1.f;
            // Outer edge of the 1.8m sidewalk; at least ~1.1m remains clear.
            const float offset=road.width*.5f-.4f;
            const V p={middle.x+nx*side*offset,road.surfaceY+.002f,middle.z+nz*side*offset};
            const float distance=std::hypot(p.x-center.x,p.z-center.z);
            bool owned=true;
            for(size_t j=0;j<m_planLots.size();++j) if(j!=lot)
            {
                const auto q=m_planLots[j].center;
                const float d=std::hypot(p.x-q.x,p.z-q.z);
                if(d<distance-.001f || (std::abs(d-distance)<=.001f && j<lot)) { owned=false; break; }
            }
            if(owned) sites.push_back({p,std::atan2(dz,dx)+(side<0 ? 3.14159265f : 0.f),distance,road.actor});
        }
    }
    std::stable_sort(sites.begin(),sites.end(),[](const Site& a,const Site& b){return a.distance<b.distance;});
    std::vector<V> placed;
    for(const auto& site:sites)
    {
        if(placed.size()==3) break; // One lamp, bench and sign per parcel at most.
        bool clear=true;
        for(V p:placed) if(std::hypot(p.x-site.p.x,p.z-site.p.z)<10.f) clear=false;
        for(const auto& road:m_roads) if(road.actor!=site.road)
        {
            const float dx=road.b.x-road.a.x,dz=road.b.z-road.a.z,l2=dx*dx+dz*dz;
            if(l2<.001f) continue;
            const float t=(std::clamp)(((site.p.x-road.a.x)*dx+(site.p.z-road.a.z)*dz)/l2,0.f,1.f);
            if(std::hypot(site.p.x-road.a.x-t*dx,site.p.z-road.a.z-t*dz)<road.width*.5f+2.f) { clear=false; break; }
        }
        for(const auto& obstacle:m_obstacles)
        {
            const float dx=site.p.x-obstacle.base.x,dz=site.p.z-obstacle.base.z;
            const float c=std::cos(obstacle.angle),s=std::sin(obstacle.angle);
            if(std::abs(dx*c+dz*s)<obstacle.width*.5f+1.2f &&
               std::abs(-dx*s+dz*c)<obstacle.depth*.5f+1.2f) { clear=false; break; }
        }
        if(!clear) continue;
        const float c=std::cos(site.angle),s=std::sin(site.angle);
        const auto at=[&](float x,float y,float z) -> V {
            return {site.p.x+x*c-z*s,site.p.y+y,site.p.z+x*s+z*c};
        };
        const Color wood={.32f,.24f,.16f,1},iron={.18f,.20f,.19f,1};
        if(placed.empty()) MarketLamp(site.p); // Reuses the existing two-light selection budget.
        else if(placed.size()==1)
        {
            ActorScope actor(*this,"Street bench");
            Box(at(0,.45f,0),1.8f,.45f,.12f,wood,site.angle);
            Box(at(0,.63f,.18f),1.8f,.10f,.43f,wood,site.angle);
            for(float x:{-.65f,.65f}) Box(at(x,0,0),.12f,.38f,.45f,iron,site.angle);
            Block(site.p,1.8f,.5f,1.06f,site.angle);
        }
        else
        {
            ActorScope actor(*this,"Street notice board");
            Box(at(0,0,0),.13f,.13f,1.95f,wood,site.angle);
            Box(at(0,1.25f,0),1.1f,.14f,.65f,wood,site.angle);
            // Pale notices on both faces: readable from either walking direction.
            for(float side:{-1.f,1.f}) for(float x:{-.25f,.23f})
                Box(at(x,1.35f,side*.075f),.34f,.01f,.40f,{.65f,.60f,.48f,1},site.angle);
            Block(site.p,1.1f,.2f,1.95f,site.angle);
        }
        placed.push_back(site.p);
    }
}
