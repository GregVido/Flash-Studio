import { equalPoint, pointKey } from './shape-geometry.js';

// Bin the lasso segments by scanline. A 60,000-edge drawing should not have
// to walk the entire mouse trail for every anchor.
export function lassoTest(points) {
    if (points.length < 3) return () => false;
    let left=Infinity, right=-Infinity, top=Infinity, bottom=-Infinity;
    for (const [x,y] of points) {
        left=Math.min(left,x); right=Math.max(right,x);
        top=Math.min(top,y); bottom=Math.max(bottom,y);
    }
    if (left===right || top===bottom) return () => false;
    const bins=Array.from({length:Math.min(96,points.length)},()=>[]);
    const bin=y=>Math.min(bins.length-1,Math.floor((y-top)/(bottom-top)*bins.length));
    let previous=points.at(-1);
    for (const [x,y] of points) {
        const [u,v]=previous;
        previous=[x,y];
        if (v===y) continue;
        const segment={x,y,v,slope:(u-x)/(v-y)};
        for (let i=bin(Math.min(y,v)),end=bin(Math.max(y,v));i<=end;i++) bins[i].push(segment);
    }
    return ([px,py])=>{
        if (px<left || px>right || py<top || py>bottom) return false;
        let inside=false;
        for (const {x,y,v,slope} of bins[bin(py)]) {
            if ((y>py)!==(v>py) && px<x+(py-y)*slope) inside=!inside;
        }
        return inside;
    };
}

export function shiftNodes(edges,indices,nodes,[dx,dy]) {
    const shift=([x,y])=>[x+dx,y+dy];
    return indices.map(index=>{
        const [a,b,c,...style]=edges[index];
        const from=nodes.has(pointKey(a)),to=nodes.has(pointKey(b));
        // Preserve the curvature of an entire translated segment. A single
        // moving anchor leaves the opposite tangent in place.
        return [from?shift(a):a,to?shift(b):b,c && from && to?shift(c):c,...style];
    });
}

// A corner may join edges in either direction. A fill on the left of one
// edge becomes a fill on the right when its direction is reversed.
function joins(edges,indices,nodes) {
    const endpoints=new Map();
    for (const i of indices) {
        for (const end of [0,1]) {
            const key=pointKey(edges[i][end]);
            if (nodes.size && !nodes.has(key)) continue;
            if (!endpoints.has(key)) endpoints.set(key,[]);
            endpoints.get(key).push({i,end});
        }
    }
    const pairs=[];
    for (const pair of endpoints.values()) {
        if (pair.length!==2) continue;
        if (pair[1].end===1) pair.reverse();
        const [a,b]=pair,one=edges[a.i],two=edges[b.i];
        if (a.i===b.i || one[5]!==two[5] || one[6]!==two[6] ||
            one[3]!==two[a.end===b.end?4:3] || one[4]!==two[a.end===b.end?3:4]) continue;
        pairs.push(pair);
    }
    return pairs;
}

export function roundCorners(edges,indices,nodes,radius) {
    if (!Number.isFinite(radius) || radius<=0) return null;
    const changed=new Map(), before=new Map(), after=new Map();
    for (const [a,b] of joins(edges,indices,nodes)) {
        const edge=edges[a.i], corner=edge[a.end];
        if (edge[2] || edges[b.i][2]) continue;
        const ends=[a,b].map(({i,end})=>edges[i][1-end]);
        const vectors=ends.map(point=>point.map((v,k)=>v-corner[k]));
        const [[x,y],[u,v]]=vectors;
        const cross=Math.abs(x*v-y*u);
        if (!cross) continue;
        const lengths=vectors.map(([x,y])=>Math.hypot(x,y));
        const cut=Math.min(...lengths.map(d=>d*.45),radius*(lengths[0]*lengths[1]+x*u+y*v)/cross);
        const points=vectors.map((vector,i)=>vector.map((d,k)=>Math.round(corner[k]+d*cut/lengths[i])));
        if (points.some((p,i)=>equalPoint(p,corner) || equalPoint(p,ends[i])) || equalPoint(...points)) continue;
        for (const [j,{i,end}] of [a,b].entries()) {
            if (!changed.has(i)) changed.set(i,edges[i].slice());
            changed.get(i)[end]=points[j];
        }
        if (!a.end) points.reverse();
        (a.end?after:before).set(a.i,[...points,corner,...edge.slice(3)]);
    }
    if (!changed.size) return null;
    const output=[],remap=new Map();
    edges.forEach((edge,i)=>{
        remap.set(i,output.length);
        if (before.has(i)) output.push(before.get(i));
        output.push(changed.get(i)??edge);
        if (after.has(i)) output.push(after.get(i));
    });
    return {edges:output,remap};
}

export function removeAnchor(edges,indices,nodes) {
    if (nodes.size!==1) return null;
    const pair=joins(edges,indices,nodes)[0];
    if (!pair) return null;
    const [a,b]=pair, edge=edges[a.i].slice();
    const far=edges[b.i][1-b.end];
    if (equalPoint(edge[1-a.end],far)) return null;
    // Do not collapse a triangular fill into two coincident straight lines.
    if (indices.some(i=>i!==a.i && i!==b.i && !edges[i][2] &&
        edges[i].slice(0,2).some(p=>equalPoint(p,far)) &&
        edges[i].slice(0,2).some(p=>equalPoint(p,edge[1-a.end])))) return null;
    edge[2]=edge[2] || edges[b.i][2] ? edge[a.end] : null;
    edge[a.end]=far;
    const result=edges.slice();
    result[a.i]=edge;
    result.splice(b.i,1);
    return result;
}
