FROM node:24-alpine
WORKDIR /app
COPY server.mjs ./
COPY public ./public
RUN mkdir /data && chown node:node /data
ENV INK_DB=/data/ink.sqlite
USER node
EXPOSE 3000
HEALTHCHECK --interval=30s --timeout=5s CMD wget -qO- http://127.0.0.1:3000/health || exit 1
CMD ["node", "server.mjs"]
